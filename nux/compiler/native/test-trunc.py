import ctypes,math,subprocess,tempfile
from pathlib import Path
with tempfile.TemporaryDirectory() as temp:
    src=Path(temp)/'round.nux'
    src.write_text('export func cut(x:f64)->f64{return trunc(x);} export func single(x:f32)->f32{return trunc(x);}')
    dll=src.with_suffix('.dll')
    subprocess.run(['out/preview-26/nux.exe','library',src,dll],check=True)
    # Load in a child so Windows releases the DLL before cleanup.
    import sys
    subprocess.run([sys.executable,'-c',"""
import ctypes,sys,math
lib=ctypes.CDLL(sys.argv[1])
for fn,t in [(lib.nx_cut,ctypes.c_double),(lib.nx_single,ctypes.c_float)]:
    fn.argtypes=[t]
    fn.restype=t
    for number in [0.,-0.,0.9,-0.5,1.8,-98.125,65536.75,1e30,1e-39]:
        x=t(number).value
        out=fn(x)
        assert out==math.trunc(x) and math.copysign(1,out)==math.copysign(1,x)
""",str(dll)],check=True)
print('Native f32 and f64 truncation passed')
