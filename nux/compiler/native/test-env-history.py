"""Exercise isolated Bonfort environments and local project history via the SDK."""
import os
import subprocess
import tempfile
from pathlib import Path

sdk=Path('out/preview-26/nux.exe').resolve()
def run(cwd,*args,ok=True,env=None):
    p=subprocess.run([sdk,*args],cwd=cwd,env=env,capture_output=True,text=True,timeout=60)
    assert (p.returncode==0)==ok,(args,p.stdout,p.stderr)
    return p.stdout.strip()

with tempfile.TemporaryDirectory() as d:
    base=Path(d)
    run(base,"new","probe")
    run(base,"new","calibrator","--lib")
    project=base/"probe"
    run(project,"add","calibrator","--path","../calibrator")
    run(project,"add","versions")
    main=project/"src"/"main.nux"
    main.write_text('''use calibrator; use versions;
func main(){
    let v=Release(1,3,4);
    assert(version_in_range(v,Release(1,2,0),Release(2,0,0)));
    assert(!same_patch_line(v,Release(1,2,0)));
    println(calibrator_answer());
}''')
    run(project,"env","create","lab")
    assert "lab" in run(project,"env","list").splitlines()
    run(project,"env","create","lab",ok=False)
    assert "semver" in run(project,"env","packages","lab")
    run(project,"pkg","vendor",base/"bundle")
    run(project,"env","import","travel",base/"bundle")
    (base/"calibrator").rename(base/"unavailable")
    assert run(project,"env","exec","lab","run").splitlines()[-1]=="42"
    run(project,"env","exec","travel","test")
    assert (project/".bonfort/envs/lab/target/probe.exe").exists()
    run(project,"run",ok=False)
    pin=project/".bonfort/envs/lab/modules/calibrator.nux"
    old=pin.read_bytes();pin.write_bytes(old+b"\n")
    run(project,"env","exec","lab","build",ok=False);pin.write_bytes(old)
    shell_env=dict(os.environ,NUX_ENV_ROOT=str(project),NUX_ENV_NAME="lab")
    assert run(project,"run",env=shell_env).splitlines()[-1]=="42"
    run(project,"add","adc",env=shell_env,ok=False)
    ref=run(project,"history","commit","First build")
    assert len(ref)==64 and run(project,"history","status")=="clean"
    run(project,"history","commit","duplicate",ok=False)
    original=main.read_bytes()
    main.write_bytes(original+b"\n")
    (project/"tests/smoke.nux").unlink()
    (project/"tests/new.nux").write_text("func main(){}")
    state=run(project,"history","status")
    assert all(s in state for s in ["M src/main.nux","D tests/smoke.nux","A tests/new.nux"]),state
    second=run(project,"history","commit","Edit tests")
    assert [line.split()[0] for line in run(project,"history","log").splitlines()]==[second,ref]
    restored=base/"restored"
    run(project,"history","restore",ref,restored)
    assert (restored/"src/main.nux").read_bytes()==original
    assert (restored/"tests/smoke.nux").is_file() and not (restored/"target").exists()
    run(project,"history","restore",ref,restored,ok=False)
    run(restored,"env","import","travel",base/"bundle")
    assert run(restored,"env","exec","travel","run").splitlines()[-1]=="42"
print("Offline local packages, transitive locks, environment isolation, tamper detection and revision recovery passed.")

