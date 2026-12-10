from pathlib import Path
from tempfile import TemporaryDirectory
import os, subprocess

sdk = Path("out/preview-26").resolve()
exe = sdk / "nux.exe"
sample = sdk / "native/modules.nux"
with TemporaryDirectory() as temp:
    root = Path(temp)
    def run(*args, error=None, env=None):
        p = subprocess.run([exe,*args], cwd=root, env=env, capture_output=True,text=True)
        log = p.stdout+p.stderr
        assert (p.returncode==0 if error is None else p.returncode!=0 and error in log), log

    run("run",sample)
    run("firmware",sample,"app.bin","--board","stm32f401re")
    src = root/"main.nux"
    for code,error in [
        ("use q15; func add(){} func main(){}","conflicting"),
        ("use calendar as c; func main(){c::absent();}","unknown member"),
        ("use calendar as c; func main(){ordinal(1,1,1);}","unknown"),
        ("use ../calendar; func main(){}","identifier"),
        ("func main(){let x="+"("*200+"0"+")"*200+";}","nesting")]:
        src.write_text(code)
        run("check",src,error=error)
    env = dict(os.environ,BONFORT_MODULES=str(root))
    src.write_text("use a; func main(){}")
    (root/"a.nux").write_text("use b;")
    (root/"b.nux").write_text("use a;")
    run("check",src,error="cyclic",env=env)
    run("new","demo")
    root = root/"demo"
    (root/"src/main.nux").write_text("use calendar as c; func main(){assert(c::ordinal(1,1,1)==1);}")
    run("build",error="calendar")
    run("add","calendar")
    run("run")
print("Module tests passed")
