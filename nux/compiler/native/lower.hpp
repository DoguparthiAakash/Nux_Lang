#include "frontend_loader.hpp"
#include "platform_ir.hpp"
#include <bit>
#include <cctype>
#include <map>
#include <set>

namespace direct {
using S = std::string;
using std::to_string;
struct Token {
  S text;
  int line;
  S module;
  size_t offset = S::npos;
};
struct SourceError : std::runtime_error {
  Token token;
  S reason;
  SourceError(const Token& at, const S& message)
      : std::runtime_error((at.module.empty() ? S{} : at.module+".nux ")+
                           "line "+to_string(at.line)+": "+message),
        token(at), reason(message) {}
};
struct Value {
  S type = "void", ir = "", slot = "", literal = "";
  bool writable = false;
};
struct Param {
  S name, type;
  int borrow;
};
struct Function {
  std::vector<Param> args;
  S result;
  size_t body;
};

struct Lower {
#ifdef NUX_BOOTSTRAP_FRONTEND
#include "bootstrap_frontend.inc"
#endif
  std::wstring dataRuntimePath;
  bool library = false, allowLibrary = false;
  std::set<S> exports;
  bool narrow = false, tiny = false, device = false;
  bool builder = false;
  bool portable = false, firmware = false;
  std::set<S> modules;
  // Only bundled libraries can be imported. Never search the working directory.

#include "modules.inc"
  std::vector<Token> tokens;
  size_t pos = 0, serial = 0;
  S globals, allocas, code;
  std::map<S, Value> locals;
  std::map<S, Function> functions;
  std::map<S, std::vector<Param>> records;
  std::set<S> active, intrinsics;
  std::vector<S> owned, temps;
  [[noreturn]] void fail(S why) {
    throw SourceError(tokens.at(pos), why);
  }
  void need(bool ok, S why) {
    if (!ok)
      fail(why);
  }
  S peek() { return tokens.at(pos).text; }
  S next() {
    need(!peek().empty(), "unexpected end of file");
    return tokens[pos++].text;
  }
  bool eat(S s) {
    if (peek() != s)
      return false;
    ++pos;
    return true;
  }
  void expect(S s) {
    if (eat(s)) return;
    // Bonfort fix and older tooling consume this exact diagnostic.
    if (s == ";") fail("expected ;");
    fail("expected " + s + ", found " +
         (peek().empty() ? S("end of file") : peek().substr(0,48)));
  }
  S name() {
    S n = next();
    need(std::isalpha((unsigned char)n[0]) || n[0] == '_',
         "expected identifier");
    return n;
  }
#ifndef NUX_BOOTSTRAP_FRONTEND
  void lex(const S &s,const S &module={}) {
    auto scan = Frontend::get().scan;
    int state = 0, line = 1;
    size_t i = 0, start = 0;
    auto byte = [&](size_t k) {
      return k < s.size() ? int((unsigned char)s[k]) : -1;
    };
    while (i < s.size() || state) {
      if (!state)
        start = i;
      int c = byte(i), step = scan(state, c, byte(i + 1));
      if (step == -3)
        throw SourceError({{},line,module,start},"malformed token or unterminated string");
      if (step != -1 && c >= 0)
        ++i;
      if (step == -1 || step == -2)
        tokens.push_back({s.substr(start, i - start), line,module,start});
      if (step == 0 && c == 10)
        ++line;
      state = step > 0 ? step : 0;
    }
    tokens.push_back({"", line,module,s.size()});
  }
#endif
  S id() {
    need(serial < 100000, "program too large");
    return "v" + to_string(++serial);
  }
  void emit(S s) { code += s + "\n"; }
  S op(S s) {
    S v = "%" + id();
    emit(v + " = " + s);
    return v;
  }
  S slot(S t) {
    S v = "%" + id();
    allocas += v + " = alloca " + ty(t) + "\n";
    return v;
  }
  static bool data(S t) { return t == "string" || t == "bytes"; }
  static bool fp(S t) { return t == "f32" || t == "f64"; }
  static bool integer(S t) {
    return t == "i8" || t == "u8" || t == "i16" || t == "u16" || t == "i32" ||
           t == "u32" || t == "i64" || t == "u64";
  }
  static bool sign(S t) { return t[0] == 'i'; }
  static int bits(S t) { return std::stoi(t.substr(1)); }
#include "array_lower.inc"
#include "numeric_lower.inc"
  S ty(S t) {
    if (arrays.count(t)) {
      auto a = arrays.at(t);
      return "[" + to_string(a.count) + " x " + ty(a.element) + "]";
    }
    if (integer(t))
      return "i" + t.substr(1);
    if (fp(t))
      return t == "f32" ? "float" : "double";
    if (t == "bool")
      return "i1";
    if (t == "char")
      return "i32";
    if (data(t))
      return "%data";
    if (t == "?byte")
      return "%option";
    if (records.count(t))
      return "%record." + t;
    fail("unknown value type " + t);
  }
  std::map<S, S> aliases;
  S type(S t) {
    if (aliases.count(t))
      return aliases.at(t);
    if (t == "int")
      return "i64";
    if (t == "isize")
      return narrow ? "i32" : "i64";
    if (t == "usize")
      return narrow ? "u32" : "u64";
    if (t == "float")
      return "f64";
    if (t == "byte")
      return "u8";
    if (t != "void")
      ty(t);
    return t;
  }
  S typed(Value v) { return ty(v.type) + " " + v.ir; }
  S field(Value v, int i) {
    return op("extractvalue " + typed(v) + ", " + to_string(i));
  }
  void check(S bad) { emit("call void @check(i1 " + bad + ")"); }
#ifndef NUX_BOOTSTRAP_FRONTEND
  static bool widens(S a, S b) {
    if (a == b)
      return true;
    if (!(integer(a) || fp(a)) || !(integer(b) || fp(b)))
      return false;
    return Frontend::get().widen(fp(a) ? 2 : sign(a), bits(a),
                                 fp(b) ? 2 : sign(b), bits(b)) != 0;
  }
#endif
  bool fits(Value v, S t) {
    if (v.literal.empty())
      return false;
    if (integer(t) && integer(v.type)) {
      bool neg = v.literal[0] == '-';
      auto n = std::stoull(v.literal.substr(neg));
      int width = bits(t) - sign(t);
      if (neg)
        return sign(t) && n <= (1ULL << width);
      return width == 64 || n < (1ULL << width);
    }
    if (fp(t) && integer(v.type)) {
      auto n = std::stoull(v.literal.substr(v.literal[0] == '-'));
      return !n ||
             std::bit_width(n) - std::countr_zero(n) <= (t == "f32" ? 24 : 53);
    }
    return fp(t) && fp(v.type) &&
           double(float(std::stod(v.literal))) == std::stod(v.literal);
  }
  Value cast(Value v, S t, bool explicitCast = false) {
    S a = v.type;
    if (t.empty() || a == t)
      return v;
    need((integer(a) || fp(a)) && (integer(t) || fp(t)),
         "cannot convert " + a + " to " + t);
    bool safe = widens(a, t) || fits(v, t);
    need(safe || explicitCast, "lossy conversion from " + a + " to " + t);
    S instr;
    if (integer(a) && integer(t)) {
      if (!safe) {
        if (sign(a) && !sign(t))
          check(op("icmp slt " + typed(v) + ", 0"));
        int width = bits(t) - sign(t);
        if (width < bits(a) - sign(a)) {
          check(op("icmp " + S(sign(a) ? "sgt " : "ugt ") + typed(v) + ", " +
                   to_string((1ULL << width) - 1)));
          if (sign(a) && sign(t))
            check(
                op("icmp slt " + typed(v) + ", -" + to_string(1ULL << width)));
        }
      }
      if (bits(a) == bits(t))
        return {t, v.ir};
      instr = bits(t) < bits(a) ? "trunc" : sign(a) ? "sext" : "zext";
    } else if (fp(a) && fp(t))
      instr = t == "f32" ? "fptrunc" : "fpext";
    else if (integer(a))
      instr = sign(a) ? "sitofp" : "uitofp";
    else {
      // Saturating intrinsics avoid poison for out-of-range conversions.
      S fn =
          "@llvm.fpto" + S(sign(t) ? "si" : "ui") + ".sat." + ty(t) + "." + a;
      intrinsics.insert("declare " + ty(t) + " " + fn + "(" + ty(a) + ")\n");
      Value r{t, op("call " + ty(t) + " " + fn + "(" + typed(v) + ")")};
      Value back = cast(r, a, true);
      check(op("fcmp une " + typed(v) + ", " + back.ir));
      auto bound = cast(real(std::ldexp(1.0, bits(t) - sign(t))), a, true);
      check(op("fcmp oge " + typed(v) + ", " + bound.ir));
      return r;
    }
    Value r{t, op(instr + " " + typed(v) + " to " + ty(t))};
    if (instr == "fptrunc" && !safe) {
      S mag = op("bitcast float " + r.ir + " to i32");
      check(op("icmp uge i32 " + op("and i32 " + mag + ", 2147483647") +
               ", 2139095040"));
    }
    return r;
  }
  Value real(double n) {
    return {"f64", "bitcast (i64 " + to_string(std::bit_cast<uint64_t>(n)) +
                       " to double)"};
  }
  Value text(S bytes) {
    S g = "@" + id(), hex;
    const char *digits = "0123456789ABCDEF";
    for (unsigned char c : bytes) {
      hex += '\\';
      hex += digits[c >> 4];
      hex += digits[c & 15];
    }
    globals += g + " = private constant [" + to_string(bytes.size() + 1) +
               " x i8] c\"" + hex + "\\00\"\n";
    return {"string",
            "{ptr " + g + ",i32 " + to_string(bytes.size()) + ",i32 0}"};
  }
  void write(Value v) {
    emit("call void @nux_write(ptr " + field(v, 0) + ",i32 " + field(v, 1) +
         ")");
  }
  Value temp(S t, S ir) {
    temps.push_back(ir);
    return {t, ir};
  }
  void consume(Value v) {
    need(v.slot.empty(), "owned values require move or clone");
    std::erase(temps, v.ir);
  }
  void cleanup(size_t start) {
    while (temps.size() > start) {
      if (!tiny)
        emit("call void @drop(%data " + temps.back() + ")");
      temps.pop_back();
    }
  }
  void drop(S p) {
    if (tiny)
      return;
    emit("call void @drop(%data " + op("load %data,ptr " + p) + ")");
  }
  void store(S p, Value v) { emit("store " + typed(v) + ",ptr " + p); }
  Value load(S n) {
    need(locals.count(n), "unknown binding " + n + ". Check the spelling or declare it with let or var");
    Value v = locals.at(n);
    v.ir = op("load " + ty(v.type) + ",ptr " + v.slot);
    if (v.type == "string")
      check(op("icmp eq ptr " + field(v, 0) + ", null"));
    return v;
  }
  void bind(S n, Value v, bool writable, int borrow = 0) {
    need(!locals.count(n), "duplicate binding " + n);
    if (borrow)
      need(!v.slot.empty() && (!writable || v.writable), "invalid borrow");
    else {
      if (data(v.type))
        consume(v);
      v.slot = slot(v.type);
      store(v.slot, v);
      if (data(v.type))
        owned.push_back(v.slot);
    }
    v.writable = writable;
    v.literal.clear();
    locals[n] = v;
  }

  Value binary(Value a, S symbol, Value b) {
    if(symbol=="<<"||symbol==">>")
      return call(symbol=="<<"?"shl":"shr",{a,b},false);
    if(symbol=="&"||symbol=="|"||symbol=="^")
      return call(symbol=="&"?"bit_and":symbol=="|"?"bit_or":"bit_xor",{a,b},false);
    need(!tiny || a.type != "string" || symbol != "+",
         "--tiny forbids string allocation");
    if (a.type == "string" && b.type == "string" && symbol == "+")
      return temp("string",
                  op("call %data @concat(" + typed(a) + "," + typed(b) + ")"));
    S t;
    for (S candidate : {a.type, b.type, S("i16"), S("i32"), S("i64"), S("f64")})
      if (widens(a.type, candidate) && widens(b.type, candidate)) {
        t = candidate;
        break;
      }
    need(!t.empty(), "no lossless common type");
    bool equality = symbol == "==" || symbol == "!=";
    need(integer(t) || fp(t) || (equality && (t == "bool" || t == "char")),
         "invalid operands");
    a = cast(a, t);
    b = cast(b, t);
    S operands = typed(a) + "," + b.ir;
    S prefix = fp(t) ? "o" : sign(t) ? "s" : "u";
    if (equality || symbol[0] == '<' || symbol[0] == '>') {
      S pred = equality ? (symbol == "==" ? "eq" : "ne")
                        : S(symbol[0] == '<' ? "l" : "g") +
                              (symbol.size() == 2 ? "e" : "t");
      if (!equality || fp(t))
        pred = (fp(t) && symbol == "!=" ? "u" : prefix) + pred;
      return {"bool", op(S(fp(t) ? "fcmp " : "icmp ") + pred + " " + operands)};
    }
    S kind = symbol == "+"   ? "add"
             : symbol == "-" ? "sub"
             : symbol == "*" ? "mul"
             : symbol == "/" ? "div"
                             : "rem";
    if (fp(t)) {
      need(kind != "rem", "floating remainder unsupported");
      return {t, op("f" + kind + " " + operands)};
    }
    if (kind == "div" || kind == "rem") {
      check(op("icmp eq " + typed(b) + ",0"));
      if (sign(t)) {
        S minval =
            op("icmp eq " + typed(a) + ",-" + to_string(1ULL << (bits(t) - 1)));
        check(op("and i1 " + minval + "," + op("icmp eq " + typed(b) + ",-1")));
      }
      return {t, op(prefix + kind + " " + operands)};
    }
    S fn = "@llvm." + prefix + kind + ".with.overflow." + ty(t),
      pair = "{" + ty(t) + ",i1}";
    intrinsics.insert("declare " + pair + " " + fn + "(" + ty(t) + "," + ty(t) +
                      ")\n");
    S r = op("call " + pair + " " + fn + "(" + typed(a) + "," + typed(b) + ")");
    check(op("extractvalue " + pair + " " + r + ",1"));
    return {t, op("extractvalue " + pair + " " + r + ",0")};
  }
  Value call(S n, std::vector<Value> args, bool statement) {
    if (numericBuiltin(n))
      return numericCall(n, args);
    auto arity = [&](size_t k) {
      need(args.size() == k, "wrong argument count for " + n);
    };
    Value a = args.empty() ? Value{} : args[0],
          b = args.size() < 2 ? Value{} : args[1];
    need(!tiny || (n != "buffer" && n != "push" && n != "clone"),
         "--tiny forbids heap operations");
#include "data_lower.inc"
    if (n == "builder_io") {
      need(builder && modules.count("builder"),
           "builder_io requires a builder project");
      arity(3);
      S fn = op("load ptr, ptr @builder_io");
      return {"u64", op("call i64 " + fn + "(" + typed(cast(a, "i32")) + "," +
                        typed(cast(b, "u32")) + "," +
                        typed(cast(args[2], "u64")) + ")")};
    }
    if (n.starts_with("volatile_")) {
      need(device && narrow && !portable,
           "volatile access requires a Cortex-M target");
      bool load = n.starts_with("volatile_read");
      S width = n.substr(load ? 13 : 14);
      need((load || n.starts_with("volatile_write")) &&
               (width == "8" || width == "16" || width == "32"),
           "invalid volatile operation");
      arity(load ? 1 : 2);
      S align = to_string(std::stoi(width) / 8);
      a = cast(a, "u32");
      check(op("icmp eq " + typed(a) + ",0"));
      check(op("icmp ne i32 " +
               op("and " + typed(a) + "," + to_string(std::stoi(align) - 1)) +
               ",0"));
      S ptr = op("inttoptr " + typed(a) + " to ptr");
      if (load)
        return {"u" + width, op("load volatile i" + width + ",ptr " + ptr +
                                ",align " + align)};
      emit("store volatile " + typed(cast(b, "u" + width)) + ",ptr " + ptr +
           ",align " + align);
      return {};
    }
    need(!firmware || (n != "print" && n != "println" && n != "device_read" &&
                       n != "device_write"),
         "standalone firmware has no console or external device hooks");
    if (n == "assert") {
      need(args.size()==1 || args.size()==2, "expected assert(condition) or assert(condition, message)");
      need(a.type == "bool", "assert requires bool. Compare two values to get true or false");
      if(args.size()==2){
        need(b.type=="string","assert message must be a string");
        need(!firmware,"firmware has no console. Use assert(condition)");
        S ok=id(), bad=id();
        split(a,ok,bad);
        label(bad);
        write(b);
        write(text("\n"));
        check("true");
        branch(ok);
        label(ok);
      }else check(op("xor " + typed(a) + ",true"));
      return {};
    }
    if (n == "bit_xor" || n == "bit_and" || n == "bit_or" || n == "shl" ||
        n == "shr") {
      arity(2);
      need(integer(a.type) && !sign(a.type), "expected unsigned integer");
      b = cast(b, a.type);
      if (n == "shl" || n == "shr")
        check(op("icmp uge " + typed(b) + "," + to_string(bits(a.type))));
      S instr = n == "shl" ? "shl" : n == "shr" ? "lshr" : n.substr(4);
      return {a.type, op(instr + " " + typed(a) + "," + b.ir)};
    }
    if (n == "app_call" || n == "app_text") {
      need(portable && modules.count("nuxe"),
           "application hooks require the Nuxe framework");
      bool text = n == "app_text";
      arity(text ? 4 : 6);
      S values;
      for (unsigned i = 0; i < (text ? 3 : 6); ++i) {
        if (i)
          values += ",";
        values += typed(cast(args[i], "i32"));
      }
      if (text) {
        need(args[3].type == "string", "expected label text");
        values += ",ptr " + field(args[3], 0) + ",i32 " + field(args[3], 1);
      }
      intrinsics.insert(
          "declare i32 @nux_" + n +
          (text ? "(i32,i32,i32,ptr,i32)\n" : "(i32,i32,i32,i32,i32,i32)\n"));
      return {"i32", op("call i32 @nux_" + n + "(" + values + ")")};
    }
    if (n == "device_read" || n == "device_write") {
      need(device && !portable, "device hooks require a freestanding target");
      bool read = n == "device_read";
      arity(read ? 1 : 2);
      S operands = typed(cast(a, "u32"));
      if (!read)
        operands += "," + typed(cast(b, "i32"));
      intrinsics.insert("declare i32 @nux_" + n +
                        (read ? "(i32) nounwind\n" : "(i32,i32) nounwind\n"));
      return {"i32", op("call i32 @nux_" + n + "(" + operands + ")")};
    }
    if (n == "print" || n == "println") {
      arity(1);
      if (a.type == "string")
        write(a);
      else if (a.type == "bool") {
        auto yes = text("true"), no = text("false");
        write({"string",
               op("select " + typed(a) + "," + typed(yes) + "," + typed(no))});
      } else if (a.type == "char")
        emit("call void @unicode(" + typed(a) + ")");
      else {
        need(integer(a.type), "unsupported print type " + a.type);
        a = cast(a, sign(a.type) ? "i64" : "u64");
        S neg = sign(a.type) ? op("icmp slt " + typed(a) + ",0") : "false";
        emit("call void @number(" + typed(a) + ",i1 " + neg + ")");
      }
      if (n == "println")
        write(text("\n"));
      return {};
    }
    if (n.starts_with("as_")) {
      arity(1);
      return cast(a, type(n.substr(3)), true);
    }
    if (n == "char") {
      arity(1);
      need(integer(a.type), "expected integer");
      a = cast(a, "u32", true);
      check(op("icmp ugt " + typed(a) + ",1114111"));
      check(op("icmp ult i32 " + op("sub " + typed(a) + ",55296") + ",2048"));
      return {"char", a.ir};
    }
    if (n == "codepoint") {
      arity(1);
      need(a.type == "char", "expected char");
      return {"u32", a.ir};
    }
    if (n == "buffer") {
      arity(0);
      return {"bytes", "zeroinitializer"};
    }
    if (n == "push") {
      arity(2);
      need(statement && a.type == "bytes" && a.writable,
           "push needs writable bytes");
      emit("call void @push(ptr " + a.slot + "," + typed(cast(b, "u8")) + ")");
      return {};
    }
    if (n == "at") {
      arity(2);
      need(a.type == "bytes" && integer(b.type), "expected bytes and index");
      b = cast(b, sign(b.type) ? "i64" : "u64");
      return {"?byte",
              op("call %option @at(" + typed(a) + "," + typed(b) + ")")};
    }
    if (n == "len") {
      arity(1);
      if (arrays.count(a.type))
        return {type("usize"), to_string(arrays.at(a.type).count)};
      need(data(a.type), "expected array, bytes or string");
      return cast({"u32", field(a, 1)}, type("usize"));
    }
    if (n == "present" || n == "value_or") {
      arity(n == "present" ? 1 : 2);
      need(a.type == "?byte", "expected optional byte");
      S present = field(a, 0);
      if (n == "present")
        return {"bool", present};
      return {"u8", op("select i1 " + present + ",i8 " + field(a, 1) + "," +
                       typed(cast(b, "u8")))};
    }
    if (n == "clone") {
      arity(1);
      need(a.type == "string", "expected string");
      return binary(a, "+", text(""));
    }
    if (records.count(n)) {
      auto &fields = records.at(n);
      arity(fields.size());
      Value v{n, "zeroinitializer"};
      for (size_t i = 0; i < args.size(); ++i)
        v.ir = op("insertvalue " + typed(v) + "," +
                  typed(cast(args[i], fields[i].type)) + "," + to_string(i));
      return v;
    }
    need(functions.count(n), "unknown or unsupported function " + n + ". Check the spelling and library imports");
    need(active.size() < 32 && active.insert(n).second,
         "recursive calls unsupported");
    auto &f = functions.at(n);
    arity(f.args.size());
    auto saved = std::move(locals);
    locals.clear();
    size_t resume = pos, base = owned.size();
    pos = f.body;
    std::map<S, int> borrows;
    for (size_t i = 0; i < args.size(); ++i) {
      auto p = f.args[i];
      if (p.borrow) {
        need(p.type.empty()||args[i].type==p.type,"borrow type mismatch in "+n+" parameter "+p.name);
        need(p.borrow != 2 || statement,
             "mutable calls must be standalone statements");
        int &prev = borrows[args[i].slot];
        need(!prev || (prev == 1 && p.borrow == 1), "conflicting borrows");
        prev = p.borrow;
      }
      bind(p.name, cast(args[i], p.type), p.borrow != 1, p.borrow);
    }
    Frame current{f.result, id(), "", owned.size()};
    auto caller = frame;
    frame = &current;
    bool complete = block();
    need(complete || current.type.empty() || current.type == "void",
         "missing return on a path in " + n);
    branch(current.exit);
    label(current.exit);
    Value r;
    if (!current.result.empty())
      r = {current.type,
           op("load " + ty(current.type) + ",ptr " + current.result)};
    frame = caller;
    release(base);
    active.erase(n);
    locals = std::move(saved);
    pos = resume;
    return data(r.type)?temp(r.type,r.ir):r;
  }
  unsigned nesting=0;
  struct Depth {
    Lower& owner;
    Depth(Lower& o):owner(o){o.need(++o.nesting<=96,"expression or call nesting limit exceeded");}
    ~Depth(){--owner.nesting;}
  };
  Value atom(bool statement = false) {
    Depth guard(*this);
    S n = next();
    Value v;
    if (n == "[")
      v = arrayLiteral();
    else if (n == "(") {
      v = expr();
      expect(")");
    } else if (n == "~") {
      v=atom();
      need(integer(v.type)&&!sign(v.type),"~ requires an unsigned integer");
      return {v.type,op("xor "+typed(v)+",-1")};
    } else if (n == "!") {
      v = cast(atom(), "bool");
      return {"bool", op("xor " + typed(v) + ",true")};
    } else if (n == "-") {
      v = atom();
      if (integer(v.type) && !v.literal.empty() && v.literal[0] != '-') {
        need(std::stoull(v.literal) <= (1ULL << 63),
             "negative integer out of range");
        return {"i64", "-" + v.ir, "", "-" + v.literal};
      }
      if (fp(v.type))
        return {v.type, op("fneg " + typed(v)), "",
                v.literal.empty() ? "" : "-" + v.literal};
      need(integer(v.type) && sign(v.type), "expected signed number");
      return binary({v.type, "0"}, "-", v);
    } else if (n == "true" || n == "false")
      v = {"bool", n};
    else if (n[0] == '"')
      v = text(n.substr(1, n.size() - 2));
    else if(n.front()=='\''){
      need(n.size()==3||n.size()==4,"expected one ASCII character");
      int code=n[1];
      if(n.size()==4){
        static const std::map<char,int> escapes={{'n',10},{'r',13},{'t',9},{'0',0},{'\\',92},{'\'',39},{'"',34}};
        need(escapes.count(n[2]),"unknown character escape");
        code=escapes.at(n[2]);
      }
      v={"char",to_string(code)};
    }
    else if (std::isdigit((unsigned char)n[0])) {
      std::erase(n, '_');
      if (n.starts_with("0b") || n.starts_with("0B"))
        n = to_string(std::stoull(n.substr(2), nullptr, 2));
      if (n.starts_with("0x") || n.starts_with("0X")) {
        need(n.size() > 2, "missing hexadecimal digits");
        n = to_string(std::stoull(n.substr(2), nullptr, 16));
      }
      if (n.find_first_of(".eE") != S::npos) {
        size_t used;
        v = real(std::stod(n, &used));
        need(used == n.size(), "invalid float");
      } else {
        auto number = std::stoull(n);
        v = {number > INT64_MAX ? "u64" : "i64", to_string(number)};
      }
      v.literal = n;
    } else if (eat("(")) {
      std::vector<Value> args;
      if (!eat(")")) {
        do {
          S context;
          if (functions.count(n) && args.size() < functions.at(n).args.size())
            context = functions.at(n).args[args.size()].type;
          if (records.count(n) && args.size() < records.at(n).size())
            context = records.at(n)[args.size()].type;
          args.push_back(arrays.count(context) && eat("[")
                             ? arrayLiteral(context)
                             : expr());
        } while (eat(","));
        expect(")");
      }
      v = call(n, args, statement);
    } else
      v = load(n);
    while (peek() == "." || peek() == "[") {
      if (eat("[")) {
        v = indexed(v, expr());
        expect("]");
        // Element borrows require alias analysis. Only expose a scalar copy.
        v.slot.clear();
        v.writable = false;
        continue;
      }
      expect(".");
      S key = name();
      need(records.count(v.type), "expected record");
      auto &fields = records.at(v.type);
      size_t i = 0;
      while (i < fields.size() && fields[i].name != key)
        ++i;
      need(i < fields.size(), "unknown field " + key);
      v = {fields[i].type, field(v, int(i))};
    }
    return v;
  }
#ifndef NUX_BOOTSTRAP_FRONTEND
  static int precedence(S s) {
    if (s.empty() || s.size() > 2)
      return 0;
    return Frontend::get().precedence(s[0], s.size() == 2 ? s[1] : 0);
  }
#endif
  void branch(S label) { emit("br label %" + label); }
  void label(S l) { emit(l + ":"); }
  void split(Value cond, S yes, S no) {
    need(cond.type == "bool", "condition must be bool");
    emit("br " + typed(cond) + ",label %" + yes + ",label %" + no);
  }
  Value expr(int level = 1) {
    Depth guard(*this);
    Value a = atom();
    while (precedence(peek()) >= level) {
      int prec = precedence(peek());
      S symbol = next();
      if (prec <= 2) {
        S rhs = id(), end = id(), p = slot("bool");
        store(p, cast(a, "bool"));
        split(a, prec == 2 ? rhs : end, prec == 2 ? end : rhs);
        label(rhs);
        size_t start = temps.size();
        store(p, cast(expr(prec + 1), "bool"));
        cleanup(start);
        branch(end);
        label(end);
        a = {"bool", op("load i1,ptr " + p)};
      } else
        a = binary(a, symbol, expr(prec + 1));
    }
    return a;
  }

  void release(size_t base) {
    while (owned.size() > base) {
      drop(owned.back());
      owned.pop_back();
    }
  }
  Value rhs(S context = "") {
    // A whole RHS has no live sibling operands that mutation could invalidate.
    if (functions.count(peek()) && tokens.at(pos + 1).text == "(") {
      for (auto &p : functions.at(peek()).args)
        if (p.borrow == 2) {
          auto value = atom(true);
          need(peek() == ";",
               "mutable call must be the complete right-hand side");
          return value;
        }
    }
    if (arrays.count(context) && eat("["))
      return arrayLiteral(context);
    if (!eat("move"))
      return expr();
    expect("(");
    Value v = load(name());
    expect(")");
    need(v.writable && v.type == "string", "move needs a mutable string");
    store(v.slot, {"string", "zeroinitializer"});
    return temp("string", v.ir);
  }
  struct Loop {
    S end, step;
    size_t base;
  };
  struct Frame {
    S type, exit, result;
    size_t base;
    std::vector<Loop> loops;
  };
  Frame *frame = nullptr;

  // Emit path-specific destruction without changing the lexical owner list.
  void jump(S target, size_t base) {
    for (size_t i = owned.size(); i > base; --i)
      drop(owned[i - 1]);
    branch(target);
    label(id()); // unreachable continuation still gets type-checked
  }
  bool conditional() {
    bool loop = next() == "while";
    S test = id(), yes = id(), no = id(), end = id();
    branch(test);
    label(test);
    size_t start = temps.size();
    expect("(");
    Value cond = expr();
    expect(")");
    cleanup(start);
    split(cond, yes, no);
    label(yes);
    if (loop)
      frame->loops.push_back({end, test, owned.size()});
    bool left = block();
    if (loop)
      frame->loops.pop_back();
    branch(loop ? test : end);
    label(no);
    bool right = false;
    if (!loop && eat("else"))
      right = peek() == "if" ? conditional() : block();
    branch(end);
    label(end);
    return left && right;
  }
  bool block() {
    expect("{");
    auto outer = locals;
    size_t base = owned.size();
    bool complete = false;
    while (!eat("}")) {
      size_t start = temps.size();
      if (peek() == "var" || peek() == "let" || peek() == "const") {
        bool mut = next() == "var";
        S n = name(), t = eat(":") ? annotation() : "";
        expect("=");
        bind(n, cast(rhs(t), t), mut);
      } else if (eat("return")) {
        Value value;
        if (peek() != ";")
          value = rhs(frame->type);
        expect(";");
        if(data(value.type))consume(value);
        if (frame->type.empty())
          frame->type = value.type;
        value = cast(value, frame->type);
        if (value.type != "void") {
          if (frame->result.empty())
            frame->result = slot(frame->type);
          store(frame->result, value);
        }
        cleanup(start);
        jump(frame->exit, frame->base);
        complete = true;
        continue;
      } else if (peek() == "break" || peek() == "continue") {
        need(!frame->loops.empty(), "loop control outside loop");
        bool stop = next() == "break";
        expect(";");
        auto loop = frame->loops.back();
        jump(stop ? loop.end : loop.step, loop.base);
        continue;
      } else if (peek() == "if" || peek() == "while") {
        complete = conditional() || complete;
        continue;
      } else if (eat("for")) {
        forLoop();
        continue;
      } else if (assignment(tokens.at(pos + 1).text) ||
                 tokens.at(pos + 1).text == "[") {
        assign();
      } else
        atom(true);
      expect(";");
      cleanup(start);
    }
    release(base);
    locals = std::move(outer);
    return complete;
  }
  S compile(S source, bool windows, bool is32) {
    narrow = is32;
    device = !windows;
    lex(source);
    resolveModules();
    while (!peek().empty()) {
      
      bool alias = eat("type");
      bool record = !alias && eat("struct");
      bool exported = !record && !alias && eat("export");
      if (!record && !alias)
        expect("func");
      S n = name();
      need(!aliases.count(n) && n != "int" && n != "float" && n != "byte" &&
               n != "usize" && n != "isize" && !numericBuiltin(n) &&
               !records.count(n) && !functions.count(n) && !integer(n) &&
               !data(n) && !fp(n) && n != "bool" && n != "char" && n != "void",
           "duplicate or reserved name");
      if (exported) {
        static const std::set<S> reserved = {
            "data_host_lf","data_i32_at","data_host_column","data_host_call","data_host_status","assert", "bit_xor",  "bit_and",   "bit_or",      "shl",
            "shr",    "app_call", "app_text",  "device_read", "device_write",
            "print",  "println",  "codepoint", "buffer",      "push",
            "at",     "len",      "present",   "value_or",    "clone",
            "move"};
        need(!reserved.count(n) && !n.starts_with("as_"),
             "reserved export name");
        exports.insert(n);
      }
      if (alias) {
        expect("=");
        S resolved = annotation();
        ty(resolved);
        aliases[n] = resolved;
        expect(";");
        continue;
      }
      if (record) {
        expect("{");
        S layout;
        std::vector<Param> fields;
        std::set<S> seen;
        while (!eat("}")) {
          expect("var");
          S key = name();
          expect(":");
          S t = annotation();
          expect(";");
          need(!data(t) && seen.insert(key).second, "duplicate or owned field");
          if (!layout.empty())
            layout += ",";
          layout += ty(t);
          fields.push_back({key, t, 0});
        }
        expect(";");
        records[n] = fields;
        globals += ty(n) + " = type {" + layout + "}\n";
      } else {
        Function f;
        expect("(");
        if (!eat(")")) {
          do {
            int borrow = eat("&") ? (eat("mut") ? 2 : 1) : 0;
            S key = name(), t = eat(":") ? annotation() : "";
            for(auto &arg:f.args)need(arg.name!=key,"duplicate parameter "+key+" in "+n);
            f.args.push_back({key, t, borrow});
          } while (eat(","));
          expect(")");
        }
        if (eat("->"))
          f.result = annotation();
        f.body = pos;
        expect("{");
        int depth = 1;
        while (depth) {
          S t = next();
          depth += (t == "{") - (t == "}");
        }
        functions[n] = f;
      }
    }
    if (allowLibrary && exports.count("build") && modules.count("builder") && windows)
      builder = true;
    if (builder) {
      need(exports.size() == 1 && exports.count("build") &&
               functions.at("build").args.empty() &&
               functions.at("build").result == "i32",
           "builder requires export func build() -> i32");
      globals += "@builder_io = internal global ptr null\n"
                 "define dllexport void @nux_builder_init(ptr %callback) {\n"
                 "store ptr %callback, ptr @builder_io\nret void\n}\n";
    }
    if (allowLibrary && !exports.empty())
      library = true;
    if (library)
      need(!exports.empty() && !functions.count("main"),
           "library needs export func and no main");
    else
      need(exports.empty() && functions.count("main"),
           "expected main without exports; use library for exports");
    // Validate unused monomorphic functions too, in discarded IR.
    for (auto &[n, f] : functions) {
      if (n.find('.') != S::npos || n == "main" || exports.count(n))
        continue;
      bool generic = false;
      for (auto &p : f.args)
        generic |= p.type.empty();
      if (generic)
        continue;
      std::vector<Value> args;
      for (auto &p : f.args)
        args.push_back({p.type, "zeroinitializer", p.borrow ? slot(p.type) : "",
                        "", true});
      call(n, args, true);
      temps.clear();
      code.clear();
      allocas.clear();
    }
    if (library) {
      S bodies;
      auto scalar = [](S t) {
        return t == "i32" || t == "u32" || t == "i64" || t == "u64" || fp(t);
      };
      for (auto n : exports) {
        auto &f = functions.at(n);
        need(scalar(f.result) || f.result == "void",
             "export requires explicit scalar or void result");
        S signature;
        std::vector<Value> args;
        for (auto &param : f.args) {
          need(!param.borrow && scalar(param.type),
               "export parameters must be explicit 32/64-bit scalars");
          Value a{param.type, "%arg" + to_string(args.size())};
          if (!signature.empty())
            signature += ",";
          signature += typed(a);
          args.push_back(a);
        }
        Value r = call(n, args, true);
        need(r.type == f.result, "invalid export " + n);
        S result = r.type == "void" ? "void" : ty(r.type);
        bodies += "define " + S(windows ? "dllexport " : "") + result +
                  " @nx_" + n + "(" + signature + ") nounwind {\n" + allocas +
                  code + "ret " + (r.type == "void" ? "void" : typed(r)) +
                  "\n}\n";
        allocas.clear();
        code.clear();
      }
      for (auto s : intrinsics)
        globals += s;
      return S(windows ? windowsIR : deviceIR) + commonIR + unicodeIR +
             globals + bodies;
    }
    auto result = call("main", {}, true);
    need(result.type == "void", "main must return void");
    for (auto s : intrinsics)
      globals += s;
    return S(windows ? windowsIR : deviceIR) + commonIR + unicodeIR + globals +
           "define void @nux_start() noreturn nounwind {\n" + allocas + code +
           "call void @nux_exit(i32 0)\nunreachable\n}\n";
  }
};
} // namespace direct
