frameworks/nova
==============

The batteries-included application framework for Nux, in the spirit of
Go's net/http: small surface, zero boilerplate, everything composable.

Quick start
-----------

```nux
import "frameworks/nova/app";

func hello_json(req: &Request) -> @own JsonValue {
    var obj = JsonValue.obj_val();
    obj.obj_keys.push("message");
    obj.obj_vals.push(JsonValue.str_val(String.from("hello from nova")));
    return obj;
}

func main() {
    var app = Nova.new();

    app.get_json("/hello", hello_json);
    app.with_middleware(log_requests);

    app.every(Duration.from_secs(30), func() {
        println("heartbeat: 30s elapsed");
    });

    app.listen(8080)?;
}
```

Run:  `nux run main.nux`
Verify contracts + proofs:  `nux verify main.nux`

What nova gives you
-------------------
- Routing (GET/POST/PUT/DELETE) on top of vortex's router
- Middleware chain with short-circuit semantics
- Built-in middleware: recover (panic -> 500), secure_headers, log_requests
- JSON responses via std/json, serialized with zero copies
- Background jobs: `app.every(duration, task)` on green threads
- Error handling via Result — `app.listen(8080)?` propagates bind failures

Design rules (matching the language's philosophy)
-------------------------------------------------
- Pure Nux. No C bindings, no foreign runtime: nova compiles with the
  same self-hosted toolchain that builds the Nux compiler itself.
- No exceptions. Every fallible operation returns Result[T, E].
- No floats in timing or ordering paths (deterministic, provable).
- Ownership stays explicit: handlers borrow the Request, own their Response.
