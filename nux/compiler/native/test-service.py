"""Loopback integration, worker failure containment, and SQLite restart test."""

import http.client
import json
import os
from pathlib import Path
import socket
import subprocess
import tempfile
from contextlib import contextmanager

base = Path(__file__).resolve().parent
sdk = base / "out/preview-21"
with tempfile.TemporaryDirectory() as folder:
    env = dict(os.environ, NUX_LLVM_BIN=str(sdk / "llvm"), TEMP=folder, TMP=folder)
    db = Path(folder) / "history.db"

    @contextmanager
    def server(source):
        with socket.socket() as probe:
            probe.bind(("127.0.0.1", 0))
            port = probe.getsockname()[1]
        p = subprocess.Popen(
            [sdk / "nux-service.exe", source, str(port), db],
            env=env,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
        )
        try:
            if not p.stdout.readline().startswith("http://"):
                raise RuntimeError(p.stderr.read())

            def request(method, url, status=200, headers=None):
                conn = http.client.HTTPConnection("127.0.0.1", port, timeout=6)
                conn.request(
                    method,
                    url,
                    headers=headers if headers is not None else {"X-Nux-Client": "1"},
                )
                r = conn.getresponse()
                body = r.read()
                conn.close()
                assert r.status == status, (url, r.status, body)
                return body if url == "/" else json.loads(body)

            yield request
        finally:
            p.terminate()
            p.communicate(timeout=5)

    with server(base / "predict.nux") as ask:
        assert b"Nux local API" in ask("GET", "/")
        assert ask("POST", "/predict?x=12") == {"y": 34}
        ask("POST", "/predict?x=2147483648", 400)
        ask("POST", "/predict?x=2", 403, {})
        ask(
            "GET",
            "/history",
            403,
            {"Origin": "https://example.org", "X-Nux-Client": "1"},
        )
        ask("GET", "/health", 400, {"Host": "example.org"})
    src = Path(folder) / "broken.nux"
    src.write_text(
        "export func predict(x:i32)->i32 { assert(x!=0); while(x<0){} return x; }"
    )
    with server(src) as ask:
        assert ask("GET", "/history") == [{"x": 12, "y": 34}]
        ask("POST", "/predict?x=0", 500)
        ask("POST", "/predict?x=-1", 500)
        assert ask("GET", "/health") == {"status": "ok"}
        assert ask("POST", "/predict?x=7") == {"y": 7}
        assert len(ask("GET", "/history")) == 2
print("HTTP, persistence, worker crash and timeout checks passed.")
