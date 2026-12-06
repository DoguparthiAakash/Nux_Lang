from pathlib import Path
import subprocess,tempfile
sdk=Path('out/preview-21').resolve()
with tempfile.TemporaryDirectory() as temp:
    root=Path(temp)
    def run(*args,error=None):
        p=subprocess.run([sdk/'nux.exe',*args],cwd=root,capture_output=True,text=True)
        log=p.stdout+p.stderr
        assert (p.returncode==0 if error is None else p.returncode!=0 and error in log),log
        return log.strip()
    src=root/'source.nux'
    body='func main(){println(sp::math_gcd(48,18));}'
    images=set()
    for imp in ['use math as sp;','from.std::use<math>as<sp>;','use<math>as<sp>;',
                'from . std :: use < math > # comment\n as < sp > ;']:
        src.write_text(imp+body)
        run('build',src,'day.exe')
        images.add((root/'day.exe').read_bytes())
    assert len(images)==1 and run('run',src)=='6'
    src.write_text('from.std::use<cloud>;from.std::use<geometry>as<g>;func main(){let p:g::Vec2=g::Vec2(1.0,2.0);assert(http_ok(200)&&p.y==2.0);}')
    run('run',src)
    for imp,err in [('from.bad::use<math>;','std'),('from.std::use<math>as<>;','identifier'),
                    ('use<math;','expected >'),('use<math>','expected ;'),
                    ('use<math>as<sp>;use<cloud>as<sp>;','conflicting')]:
        src.write_text(imp+body)
        run('check',src,error=err)
    run('new','mine','--lib')
    run('new','app')
    root=root/'app'
    file=root/'src/main.nux'
    file.write_text('from.std::use<math>as<sp>;'+body)
    run('add','util')
    run('check',error='undeclared import')
    run('add','math')
    before=(root/'Bonfort.lock').read_bytes()
    run('fmt')
    assert run('run').endswith('6')
    assert (root/'Bonfort.lock').read_bytes()==before
    run('add','mine','--path','../mine')
    file.write_text('from.std::use<mine>;func main(){}')
    run('check',error='bundled')
    file.write_text('use<mine>as<m>;func main(){assert(m::mine_answer()==42);}')
    run('run')
print("Compact imports, identical binaries, project locks and local dependencies passed")
