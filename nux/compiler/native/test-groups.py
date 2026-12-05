from pathlib import Path
import subprocess,tempfile
sdk=Path('out/preview-18').resolve()
with tempfile.TemporaryDirectory() as temp:
    root=Path(temp)
    def run(*args,error=None):
        p=subprocess.run([sdk/'nux.exe',*args],cwd=root,capture_output=True,text=True)
        log=p.stdout+p.stderr
        assert (p.returncode==0 if error is None else p.returncode!=0 and error in log),log
        return log
    sample=sdk/'native/families.nux'
    run('run',sample)
    run('new','demo')
    root=root/'demo'
    file=root/'src/main.nux'
    file.write_bytes(sample.read_bytes())
    for name in 'util api cloud ml dl sdk embedded visual'.split():run('add',name)
    lock=root/'Bonfort.lock'
    before=lock.read_bytes()
    assert b'pagination' in before and b'layers' in before
    assert 'Library groups passed' in run('run')
    assert before==lock.read_bytes()
    file.write_text('use layers; func main(){}')
    run('check',error='undeclared import')
    file.write_text('use cloud as c; func main(){assert(c::partition(10,3,2).count==3);}')
    run('firmware',file,'demo.bin','--board','stm32f103c8')
    file.write_text('use cloud as c; func main(){println(page_slice(2,0,1).count);}')
    run('check',error='unknown')
print('Grouped imports and lock tests passed')
