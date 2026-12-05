// Members of Lower. Fixed arrays have value semantics and no heap storage.
struct Array {
  S element;
  unsigned count;
};
std::map<S, Array> arrays;

unsigned lengthLiteral() {
  S digits = next();
  need(digits.find_first_not_of("0123456789") == S::npos,
       "expected constant array length");
  auto n = std::stoull(digits);
  need(n > 0 && n <= 256, "array length must be 1 through 256");
  return static_cast<unsigned>(n);
}
S arrayType(S t, unsigned count) {
  need(integer(t) || fp(t) || t == "char" || t == "bool",
       "array elements must be scalars");
  S key = "[" + t + ";" + to_string(count) + "]";
  arrays[key] = {t, count};
  return key;
}
S annotation() {
  if (!eat("["))
    return typeName();
  S t = typeName();
  expect(";");
  unsigned n = lengthLiteral();
  expect("]");
  return arrayType(t, n);
}
Value arrayLiteral(S context = "") {
  std::vector<Value> items;
  items.push_back(expr());
  if (eat(";")) {
    unsigned n = lengthLiteral();
    Value seed = items.front();
    items.resize(n, seed);
  } else
    while (eat(",") && peek() != "]") {
      need(items.size() < 256, "array too long");
      items.push_back(expr());
    }
  expect("]");
  S element =
      arrays.count(context) ? arrays.at(context).element : items.front().type;
  S t = arrayType(element, static_cast<unsigned>(items.size()));
  need(context.empty() || context == t,
       "array length or element type mismatch");
  Value v{t, "poison"};
  for (unsigned i = 0; i < items.size(); ++i)
    v.ir = op("insertvalue " + typed(v) + "," + typed(cast(items[i], element)) +
              "," + to_string(i));
  return v;
}
Value indexed(Value v, Value index) {
  need(arrays.count(v.type) && integer(index.type),
       "indexing requires array and integer");
  auto a = arrays.at(v.type);
  index = cast(index, sign(index.type) ? "i64" : "u64");
  // Unsigned comparison catches negative signed indices too, before pointer
  // arithmetic.
  check(op("icmp uge " + typed(index) + "," + to_string(a.count)));
  if (v.slot.empty()) {
    v.slot = slot(v.type);
    store(v.slot, v);
  }
  S p = op("getelementptr " + ty(v.type) + ",ptr " + v.slot + ",i32 0," +
           typed(index));
  return {a.element, op("load " + ty(a.element) + ",ptr " + p), p, "",
          v.writable};
}

void forLoop() {
  S n = name();
  expect("in");
  size_t start = temps.size();
  Value first = expr(), last, sequence;
  bool range = eat("..");
  if (range) {
    last = expr();
    need(integer(first.type) && integer(last.type),
         "range endpoints must be integers");
    S t = first.literal.empty() ? first.type : last.type;
    first = cast(first, t);
    last = cast(last, t);
  } else {
    need(arrays.count(first.type), "for expects array or start..end");
    sequence = first;
    sequence.slot = slot(first.type);
    store(sequence.slot, first);
    first = {type("usize"), "0"};
    last = {first.type, to_string(arrays.at(sequence.type).count)};
  }
  cleanup(start);
  auto saved = locals;
  S counter = slot(first.type), test = id(), body = id(), end = id();
  store(counter, first);
  branch(test);
  label(test);
  Value i{first.type, op("load " + ty(first.type) + ",ptr " + counter)};
  split(binary(i, "<", last), body, end);
  label(body);
  bind(n, range ? i : indexed(sequence, i), false);
  S step = id();
  frame->loops.push_back({end, step, owned.size()});
  block();
  frame->loops.pop_back();
  branch(step);
  label(step);
  // i < last proves this increment cannot overflow.
  store(counter, {i.type, op("add " + typed(i) + ",1")});
  branch(test);
  label(end);
  locals = std::move(saved);
}

static bool assignment(S s) {
  return s == "=" || s == "+=" || s == "-=" || s == "*=" || s == "/=" ||
         s == "%=" || s == "&=" || s == "|=" || s == "^=";
}
void assign() {
  S n = name();
  need(locals.count(n) && locals.at(n).writable,
       "assignment needs mutable binding");
  Value dest = locals.at(n);
  if (eat("[")) {
    dest = indexed(load(n), expr());
    expect("]");
  }
  S symbol = next();
  need(assignment(symbol), "expected assignment");
  Value v;
  if (symbol == "=")
    v = cast(rhs(dest.type), dest.type);
  else {
    need(integer(dest.type) || fp(dest.type),
         "compound assignment requires numeric destination");
    dest.ir = op("load " + ty(dest.type) + ",ptr " + dest.slot);
    v = binary(dest, symbol.substr(0, 1), cast(expr(), dest.type));
  }
  if (data(v.type)) {
    consume(v);
    drop(dest.slot);
  }
  store(dest.slot, v);
}
