import subprocess,tempfile
from pathlib import Path
sdk=Path('out/preview-26/nux.exe').resolve()
previous=Path('out/preview-23/nux.exe').resolve()
with tempfile.TemporaryDirectory() as tmp:
    root=Path(tmp)
    def invoke(exe,*args,ok=True):
        p=subprocess.run([exe,*args],cwd=root,text=True,capture_output=True)
        assert (p.returncode==0)==ok,(p.stdout,p.stderr)
    src=root/'check.nux'
    src.write_text('''use datamining;use tensor;use preprocess;func main(){
        let v=[1.0];let masked=[false];let s=summarize_column(v,masked);assert(s.count==0);
        let rows:[u32;2]=[0,0];let r=score_rule(rows,1,2);assert(!r.defined);
        let hi:[u32;1]=[2147483649];let pair=strongest_pair(hi,32);
        assert(pair.count==1 && pair.second==2147483648);
        assert(unit_scale(fit_scale(v),1.0)==0.0);
        let cx=[0.0,4.0];let cy=[0.0,0.0];let x=[2.0];let y=[0.0];
        var nx=[0.0;2];var ny=[0.0;2];
        let loss=lloyd_step(x,y,cx,cy,nx,ny);
        assert(nx[0]==2.0 && nx[1]==4.0 && loss==4.0);
    }''')
    invoke(sdk,'run',src,'--tiny')
    src.write_text('use tensor;func main(){let a=[2.0];let b=[3.0];var c=[0.0];matmul(a,b,2,1,1,c);}')
    invoke(sdk,'run',src,ok=False)
    invoke(previous,'new','sample')
    root=root/'sample'
    for name in ('analytics','ml','dl'):invoke(previous,'add',name)
    old=(root/'Bonfort.lock').read_bytes()
    invoke(sdk,'build')
    assert old==(root/'Bonfort.lock').read_bytes()
    (root/'src/main.nux').write_text('use dl;func main(){let a=[2.0];let b=[3.0];var c=[0.0];matmul(a,b,1,1,1,c);assert(c[0]==6.0);}')
    invoke(sdk,'check',ok=False)
    invoke(sdk,'lock')
    invoke(sdk,'run')
print('Data boundaries and previous project locks passed')
