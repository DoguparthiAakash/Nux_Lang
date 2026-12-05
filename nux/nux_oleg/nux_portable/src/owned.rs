use crate::lexer::{Lexer, Token};
use std::{
    fs,
    io::Write,
    path::Path,
    process::{Command, Stdio},
};

// Restrict the target grammar: never splice arbitrary source or Rust names.
// Keep line numbers so rustc points back to the corresponding Nux line.
fn lower(source: &str) -> Result<String, String> {
    use Token::*;
    let mut lexer = Lexer::owned(source);
    let mut out =
        std::string::String::from("#![forbid(unsafe_code)] #![allow(unused_mut, unused_parens)] ");
    let mut line = 1;
    let mut previous = EOF;
    loop {
        let (token, span) = lexer.next_token();
        while line < span.line {
            out.push('\n');
            line += 1;
        }
        let unsupported = || {
            format!(
                "{}:{}: unsupported in build-owned: {:?}",
                line, span.col, token
            )
        };
        let dynamic;
        let piece = match &token {
            EOF => break,
            Func => "fn",
            Var => "let mut",
            Const => "let",
            Mut if previous == Var => "",
            Mut => "mut",
            Return => "return",
            If => "if",
            Else => "else",
            While => "while",
            Break => "break",
            Continue => "continue",
            True => "true",
            False => "false",
            KwInt | KwI64 => "i64",
            KwFloat | KwF64 => "f64",
            KwString => "String",
            Identifier(s) if s == "&" => "&",
            Identifier(s) if previous == Dot => match s.as_str() {
                "clone" | "push_str" | "clear" | "len" | "is_empty" => s,
                _ => return Err(unsupported()),
            },
            Identifier(s) if s == "main" || s == "bool" => s,
            Identifier(s) if s.bytes().all(|b| b.is_ascii_alphanumeric() || b == b'_') => {
                dynamic = format!("nux_{}", s);
                &dynamic
            }
            String(s) => {
                dynamic = format!("String::from({:?})", s);
                &dynamic
            }
            Number(n) => {
                dynamic = format!("{}i64", n);
                &dynamic
            }
            Float(n) if n.is_finite() => {
                dynamic = format!("{:?}f64", n);
                &dynamic
            }
            Print | Println => {
                if lexer.next_token().0 != LParen {
                    return Err(format!("{}: expected '(' after print", line));
                }
                if token == Print {
                    "print!(\"{}\","
                } else {
                    "println!(\"{}\","
                }
            }
            LParen => "(",
            RParen => ")",
            LBrace => "{",
            RBrace => "}",
            Colon => ":",
            Comma => ",",
            SemiColon => ";",
            Dot => ".",
            Arrow => "->",
            Plus => "+",
            Minus => "-",
            Star => "*",
            Slash => "/",
            Percent => "%",
            Eq => "=",
            EqEq => "==",
            NotEq => "!=",
            Lt => "<",
            Gt => ">",
            LtEq => "<=",
            GtEq => ">=",
            And => "&&",
            Or => "||",
            Not => "!",
            As => "as",
            _ => return Err(unsupported()),
        };
        out.push_str(piece);
        out.push(' ');
        previous = token;
    }
    Ok(out)
}

pub fn build(args: &[String]) -> Result<(), Box<dyn std::error::Error>> {
    let [input, output] = args else {
        return Err("Usage: nux build-owned <source.nux> <output_binary>".into());
    };
    let target = std::env::current_dir()?.join(output);
    if target.exists() && target.canonicalize()? == Path::new(input).canonicalize()? {
        return Err("output would overwrite the source".into());
    }
    let code = lower(&fs::read_to_string(input)?).map_err(|e| format!("{input}:{e}"))?;
    let mut child = Command::new("rustc")
        .args([
            "--edition=2021",
            "--crate-name=nux_program",
            "-Copt-level=3",
            "-o",
        ])
        .arg(target)
        .arg("-")
        .stdin(Stdio::piped())
        .spawn()
        .map_err(|e| format!("cannot start rustc: {e}"))?;
    let written = child.stdin.take().unwrap().write_all(code.as_bytes());
    let status = child.wait()?;
    written?;
    if !status.success() {
        return Err(format!(
            "{input}: native compilation failed (diagnostic lines refer to this file)"
        )
        .into());
    }
    Ok(())
}
