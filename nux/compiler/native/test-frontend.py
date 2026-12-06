"""Optional ABI regression tests. Python is only the external test caller."""

import ctypes as ct
import itertools
import subprocess
from pathlib import Path
from tempfile import TemporaryDirectory
import _ctypes

sdk = Path(__file__).resolve().parent / "out/preview-21"


def nux(*args, valid=True):
    p = subprocess.run([sdk / "nux.exe", *args], capture_output=True, text=True)
    assert (p.returncode == 0) == valid, (args, p.stdout, p.stderr)
    return p.stdout


nux("verify-frontend")
front = ct.CDLL(str(sdk / "native/out/frontend.dll"))
types = [(k, w) for k in (0, 1) for w in (8, 16, 32, 64)] + [(2, 32), (2, 64)]


def bounds(k, w):
    return (-(1 << (w - 1)), (1 << (w - 1)) - 1) if k else (0, (1 << w) - 1)


for (a, x), (b, y) in itertools.product(types, repeat=2):
    if a == 2:
        expected = b == 2 and y >= x
    elif b == 2:
        expected = max(abs(v) for v in bounds(a, x)) <= 2 ** (24 if y == 32 else 53)
    else:
        lo, hi = bounds(b, y)
        expected = all(lo <= v <= hi for v in bounds(a, x))
    assert front.nx_widen(a, x, b, y) == expected
_ctypes.FreeLibrary(front._handle)

with TemporaryDirectory() as folder:
    dll = Path(folder) / "example.dll"
    nux("library", sdk / "native/exports.nux", dll, "--tiny")
    lib = ct.CDLL(str(dll))
    lib.nx_distance2.argtypes = [ct.c_double, ct.c_double]
    lib.nx_distance2.restype = ct.c_double
    assert lib.nx_distance2(3, 4) == 25
    lib.nx_mix.restype = ct.c_uint32
    for word in (0, 1, 0xFFFFFFFF, 0xABCD1234):
        v = word ^ 0xABCD1234
        assert lib.nx_mix(ct.c_uint32(word)) == ((v << 7) | (v >> 25)) & 0xFFFFFFFF
    _ctypes.FreeLibrary(lib._handle)
    src = Path(folder) / "case.nux"
    src.write_text("func main(){assert(0b1010_1100==172 && 1_000+3*2==1006); } # EOF")
    nux("run", src, "--tiny")
    for literal in ("0b", "0b2", "0b102", "0x_1", "1__2", "1_", "1e+"):
        src.write_text("func main(){println(" + literal + ");}")
        nux("check", src, valid=False)
    for sig in (
        "f(x) -> int",
        "f(&x: i32) -> int",
        "f(x: string) -> int",
        "f(x: i32)",
        "print(x:i32) -> int",
    ):
        src.write_text("export func " + sig + "{return 0;}")
        nux("library", src, dll, valid=False)
    nux(
        "object",
        sdk / "native/exports.nux",
        Path(folder) / "device.o",
        "--target",
        "cortex-m4",
    )
print("Native exports, 100 widening pairs, lexical and ABI rejection tests passed.")
