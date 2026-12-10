import subprocess,tempfile,struct,sys
from pathlib import Path
sdk=Path(sys.argv[1] if len(sys.argv)>1 else 'out/preview-26/nux.exe').resolve()
with tempfile.TemporaryDirectory() as tmp:
    src=Path(tmp)/'test.nux'
    obj=src.with_suffix('.o')
    def run(*args,ok=True):
        p=subprocess.run([sdk,*args],capture_output=True,text=True,timeout=30)
        assert (p.returncode==0)==ok,(args,p.returncode,p.stdout,p.stderr)
        return p
    assert run('run','functions.nux','--limited').stdout.strip()=='Hello Nux'
    run('run','resources.nux','--processes','1','--memory-mib','16')
    for flag in ('--memory-mib','--timeout-ms','--processes'):
        run('run','resources.nux',flag,'0',ok=False)
    src.write_text('func main(){while(true){}}')
    assert run('run',src,'--timeout-ms','100',ok=False).returncode==124
    src.write_text('func main(){var s="x";for i in 0..23{s=s+s;}assert(len(s)==as_usize(8388608));}')
    run('run',src,'--memory-mib','64')
    assert run('run',src,'--memory-mib','8',ok=False).returncode!=124
    src.write_text('func build(&x:string)->string{return x+x;}func main(){let x="abcdefgh";for i in 0..500000{let s=build(x);assert(len(s)==as_usize(16));}}')
    run('run',src,'--memory-mib','8')
    for code in ['func f(x,x){}func main(){}',
                 'func f(&x:string)->string{return x;}func main(){}',
                 'func f(&mut x:i64){}func main(){var n:i32=1;f(n);}',
                 'func f(&mut x,&y){}func main(){var n=1;f(n,n);}']:
        src.write_text(code)
        run('check',src,ok=False)
    profiles=[["cortex-m0",40,1],["cortex-m7",40,1],["cortex-m33",40,1],["armv7a-none",40,1],["riscv32-none",243,1],["rv32i",243,1],["rv64i",243,2],["i386-none",3,1],["ppc32-none",20,1],["ppc64le-none",21,2],["mipsel-none",8,1],["sparc-none",2,1],["s390x-none",22,2],["loongarch64-none",258,2]]
    for name,machine,width in profiles:
        run('object','chip.nux',obj,'--target','unknown','--isa',name)
        image=obj.read_bytes()
        assert image[:4]==b'\x7fELF' and image[4]==width
        assert struct.unpack_from(('<' if image[5]==1 else '>')+'HH',image,16)==(1,machine),name
    for args in [['--isa','invalid'],['--isa','windows-x64']]:
        run('object','chip.nux',obj,'--target','unknown',*args,ok=False)
print('Functions, resource limits and',len(profiles),'ELF targets passed')
