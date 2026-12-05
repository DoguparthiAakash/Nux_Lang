from pathlib import Path
import subprocess, tempfile
sdk=Path("out/preview-13").resolve()
with tempfile.TemporaryDirectory() as tmp:
    root=Path(tmp)
    def run(*args, error=None):
        p=subprocess.run([sdk/"nux.exe",*args],cwd=root,capture_output=True,text=True)
        log=p.stdout+p.stderr
        assert (p.returncode==0 if error is None else p.returncode!=0 and error in log),log
        return log
    assert run("run",sdk/"native/weekday.nux").strip()=="Tuesday"
    assert run("run",sdk/"native/recover.nux").strip().endswith("4")
    src=root/"test.nux"
    src.write_text("""readable
use checked
function double(n: int) returns int {
    return n*2
}
function main() {
    var count = 0
    while count < 3 {
        count += 1
    }
    expect double(count) is 6 and count is not 0
    expect not try_divide(-2147483648,-1).ok
    expect not try_add(2147483647,1).ok
    expect not try_subtract(-2147483648,1).ok
    expect not try_multiply(99999,99999).ok
    expect try_add(3,4).value is 7
    expect true or false
}
""")
    run("run",src)
    run("firmware",src,"test.bin","--board","stm32f103c8")
    for code,err in [('if true','line 2: add {'),('say missing','unknown binding'),('expect 3','bool'),
                     ('say (5','missing'),('if true {','close'),('expect false because "bad value"','bad value')]:
        src.write_text("readable\n"+code)
        run("run",src,error=err)
    src.write_text("func main(){let is=2;let expect=is;assert(expect==2);}")
    run("run",src)
    run("new","demo")
    root=root/"demo"
    (root/"src/main.nux").write_bytes((sdk/"native/weekday.nux").read_bytes())
    run("check",error="undeclared import")
    run("add","calendar")
    run("fmt")
    assert "Tuesday" in run("run")
print("Readable syntax and recovery tests passed")
