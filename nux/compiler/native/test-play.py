from pathlib import Path
import tempfile, subprocess
sdk=Path('out/preview-21').resolve()
exe=sdk/'nux.exe'
with tempfile.TemporaryDirectory() as folder:
    root=Path(folder)
    def run(*args,commands=None,ok=True):
        p=subprocess.run([exe,*args],input=commands,cwd=root,capture_output=True,text=True,timeout=60)
        assert (p.returncode==0)==ok,p.stderr
        return p.stdout+p.stderr
    log=run("play",commands="""= 2+3
use alignment;
func main(){ missing(); }
:check
:replace 2 func main(){ println(align_up(17,8).value); }
:check
:run
:save trial.nux
:clear
:demo
:save trial.nux
:quit
""")
    for text in ("1> 5","Buffer kept","Checked","3> 24","cannot save"):
        assert text in log,log
    assert run("run","trial.nux").strip()=="24"
    sample=sdk/"native/systems.nux"
    run("run",sample)
    run("firmware",sample,"test.bin","--board","stm32f103c8")
    for expr in ("as_u8(1)<<8","as_u32(2)>>32","~true","1<<2"):
        (root/"bad.nux").write_text("func main(){println("+expr+");}")
        run("run","bad.nux",ok=False)
print("Terminal, unsigned operators and systems libraries passed")
