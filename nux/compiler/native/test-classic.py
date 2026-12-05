from pathlib import Path
import subprocess, tempfile
sdk=Path("out/preview-18").resolve()
with tempfile.TemporaryDirectory() as tmp:
    root=Path(tmp)
    def run(*args,error=None):
        p=subprocess.run([sdk/"nux.exe",*args],cwd=root,capture_output=True,text=True)
        log=p.stdout+p.stderr
        assert (p.returncode==0 if error is None else p.returncode!=0 and error in log),log
        return log.strip()
    assert run("run",sdk/"native/weekday.nux")=="Tuesday"
    assert run("run",sdk/"native/recover.nux").endswith("4")
    src=root/"test.nux"
    code=r"""use checked;
func main() {
    let is:u32=5;
    let expect:u32=3;
    assert((is & expect)==1 && (is | expect)==7 && (is ^ expect)==6);
    assert(is | expect ^ is & expect == 7);
    assert('}'!='{' && '"'!='\'' && '#'!='\\' && '$'!='@');
    assert(codepoint('\n')==10 && 'A'==char(65));
    assert(!try_divide(-2147483648,-1).ok);
    assert(!try_add(2147483647,1).ok);
    assert(!try_subtract(-2147483648,1).ok);
    assert(!try_multiply(99999,99999).ok);
}"""
    binaries = []
    for text in (code,code.replace("\n"," ")):
        src.write_text(text)
        run("run",src)
        run("firmware",src,"test.bin","--board","stm32f103c8")
        run("build",src,"test.exe")
        binaries.append(((root/"test.exe").read_bytes(),(root/"test.bin").read_bytes()))
    assert binaries[0]==binaries[1], "Line breaks changed generated code"
    for text,error in [('readable\nsay 1','preview-13'),('func main(){assert(false,"failed check");}','failed check'),
                       ("func main(){println('ab');}","malformed"),("func main(){println('\\z');}","escape"),
                       ('func main(){assert(true,2);}','string'),('func main(){println(1 & 2);}','unsigned')]:
        src.write_text(text)
        run("run",src,error=error)
    run("new","demo")
    root=root/"demo"
    (root/"src/main.nux").write_text(code)
    run("add","checked")
    run("fmt")
    run("run")
print("Classic syntax tests passed")
