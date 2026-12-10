// Members of Lower. Intrinsics retain the first operand's type.
static bool numericBuiltin(S n) {
  static const std::set<S> names = {"min",
                                    "max",
                                    "clamp",
                                    "abs",
                                    "trunc",
                                    "floor",
                                    "ceil",
                                    "sqrt",
                                    "popcount",
                                    "leading_zeros",
                                    "trailing_zeros",
                                    "rotate_left",
                                    "rotate_right",
                                    "swap_bytes",
                                    "wrapping_add",
                                    "wrapping_sub",
                                    "wrapping_mul",
                                    "saturating_add",
                                    "saturating_sub"};
  return names.count(n);
}
Value numericCall(S n, std::vector<Value> args) {
  bool rotate = n.starts_with("rotate_");
  bool wrap = n.starts_with("wrapping_");
  bool sat = n.starts_with("saturating_");
  unsigned count = n == "clamp"                                        ? 3
                   : rotate || wrap || sat || n == "min" || n == "max" ? 2
                                                                       : 1;
  need(args.size() == count, "wrong argument count for " + n);
  Value a = args[0];
  S t = a.type;
  bool realOp = n == "sqrt" || n == "trunc" || n == "floor" || n == "ceil";
  need(realOp ? fp(t) : integer(t) || (n == "abs" && fp(t)),
       "invalid type for " + n);
  S T = ty(t), prefix = sign(t) ? "s" : "u";
  for (unsigned i = 1; i < count; ++i)
    args[i] = cast(args[i], t);
  // Baseline Windows x64 lacks SSE4.1 round instructions and has no libm.
  // Clear fractional mantissa bits, preserving sign, infinities and NaNs.
  if (n == "trunc" && !portable) {
    bool single = t == "f32";
    S I = single ? "i32 " : "i64 ";
    S raw = op("bitcast " + typed(args[0]) + " to " + I);
    S high = op("lshr " + I + raw + (single ? ",23" : ",52"));
    S exponent = op("and " + I + high + (single ? ",255" : ",2047"));
    S count = op("sub " + I + (single ? "150," : "1075,") + exponent);
    S bounded = op("and " + I + count + (single ? ",31" : ",63"));
    S mask = op("shl " + I + "-1," + bounded);
    S cut = op("and " + I + raw + "," + mask);
    S signbit = op("and " + I + raw + (single ? ",2147483648" : ",9223372036854775808"));
    S fractionOnly = op("icmp ult " + I + exponent + (single ? ",127" : ",1023"));
    S whole = op("icmp sle " + I + count + ",0");
    S low = op("select i1 " + fractionOnly + "," + I + signbit + "," + I + cut);
    S result = op("select i1 " + whole + "," + I + raw + "," + I + low);
    return {t,op("bitcast " + I + result + " to " + T)};
  }
  auto intrinsic = [&](S key, std::vector<Value> operands) -> Value {
    S fn = "@llvm." + key + "." + (fp(t) ? t : T), signature, values;
    for (auto v : operands) {
      if (!signature.empty()) {
        signature += ",";
        values += ",";
      }
      signature += ty(v.type);
      values += typed(v);
    }
    intrinsics.insert("declare " + T + " " + fn + "(" + signature + ")\n");
    return {t, op("call " + T + " " + fn + "(" + values + ")")};
  };
  if (n == "min" || n == "max")
    return intrinsic(prefix + n, args);
  if (n == "clamp") {
    check(binary(args[1], ">", args[2]).ir);
    return intrinsic(prefix + "min",
                     {intrinsic(prefix + "max", {a, args[1]}), args[2]});
  }
  if (n == "abs") {
    if (fp(t))
      return intrinsic("fabs", args);
    if (!sign(t))
      return {t, a.ir};
    check(op("icmp eq " + typed(a) + ",-" + to_string(1ULL << (bits(t) - 1))));
    return intrinsic("abs", {a, {"bool", "false"}});
  }
  if (realOp)
    return intrinsic(n, args);
  if (wrap)
    return {t, op(n.substr(9) + " " + typed(a) + "," + args[1].ir)};
  if (sat)
    return intrinsic(prefix + n.substr(11) + ".sat", args);
  need(!sign(t), "bit operations require unsigned integers");
  if (rotate)
    return intrinsic(n == "rotate_left" ? "fshl" : "fshr", {a, a, args[1]});
  if (n == "popcount")
    return intrinsic("ctpop", args);
  if (n == "swap_bytes") {
    if (t == "u8")
      return {t, a.ir};
    return intrinsic("bswap", args);
  }
  return intrinsic(n == "leading_zeros" ? "ctlz" : "cttz",
                   {a, {"bool", "false"}});
}

