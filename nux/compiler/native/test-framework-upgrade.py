from pathlib import Path
import subprocess,tempfile
prev=Path("out/preview-22/nux.exe").resolve()
new=Path("out/preview-26/nux.exe").resolve()
with tempfile.TemporaryDirectory() as folder:
    root=Path(folder)
    def run(exe,*args,ok=True):
        result=subprocess.run([exe,*args],cwd=root,text=True,capture_output=True)
        assert (result.returncode==0)==ok,(args,result.stdout,result.stderr)
        return result.stdout
    run(prev,"new","compat")
    root=root/"compat"
    for mod in ("control","ticks","service","moments"):run(prev,"add",mod)
    src=root/"src/main.nux"
    src.write_text("use moments;use ticks;use service;use control;func main(){assert(ticks_after(2,3)==5 && http_retryable(503) && schmitt(false,5,1,4));println(observe(Moments(0,0.0,0.0),3.0).count);}")
    lock=root/"Bonfort.lock"
    original=lock.read_bytes()
    assert run(prev,"run").strip().endswith("1") and run(new,"run").strip().endswith("1")
    assert lock.read_bytes()==original
    src.write_text("use moments;func main(){let a=observe(Moments(0,0.0,0.0),2.0);let b=observe(Moments(0,0.0,0.0),4.0);let c=merge_moments(a,b);assert(c.mean==3.0 && sample_variance(c)==2.0);}")
    run(new,"check",ok=False)
    run(new,"lock")
    assert lock.read_bytes()!=original
    run(new,"run")
    for mod,sample in (("telemetry","sensor_pipeline"),("serviceflow","request_flow")):
        run(new,"add",mod)
        src.write_bytes((new.parent/"native"/(sample+".nux")).read_bytes())
        print(run(new,"run","--tiny").strip())
print("Preview 22 locks and explicit upgrade passed")
