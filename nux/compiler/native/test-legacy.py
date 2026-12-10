"""Run PE32 and execute ELF32 in a CPU emulator with write/exit hooks."""
from pathlib import Path
import subprocess, sys, struct, tempfile
sys.path.insert(0,"out/emutools")
from unicorn import Uc, UC_ARCH_X86, UC_MODE_32, UC_HOOK_INTR
from unicorn.x86_const import *
from elftools.elf.elffile import ELFFile
sdk=Path('out/preview-26/nux.exe').resolve()

def emulate(file,expected,status):
    cpu=Uc(UC_ARCH_X86,UC_MODE_32)
    cpu.ctl_set_cpu_model(UC_CPU_X86_486)
    with file.open("rb") as f:
        elf=ELFFile(f)
        assert elf['e_machine']=='EM_386'
        entry=elf['e_entry']
        for s in elf.iter_segments():
            assert s['p_type'] not in ('PT_INTERP','PT_DYNAMIC')
            if s['p_type']!='PT_LOAD':continue
            addr=s['p_vaddr']
            cpu.mem_map(addr&~4095, ((addr%4096+s['p_memsz']+4095)//4096)*4096)
            cpu.mem_write(addr,s.data())
    cpu.mem_map(0x70000000,65536)
    cpu.reg_write(UC_X86_REG_ESP,0x7000fff0)
    output=bytearray()
    exits=[]
    retry=True
    def syscall(c,vector,_):
        nonlocal retry
        assert vector==128
        nr,fd,p,n=map(c.reg_read,(UC_X86_REG_EAX,UC_X86_REG_EBX,UC_X86_REG_ECX,UC_X86_REG_EDX))
        if nr==1:
            exits.append(fd)
            c.emu_stop()
            return
        assert nr==4 and fd==1
        if retry:
            retry=False
            c.reg_write(UC_X86_REG_EAX,0xfffffffc)
            return
        n=min(n,2)
        output.extend(c.mem_read(p,n))
        c.reg_write(UC_X86_REG_EAX,n)
    cpu.hook_add(UC_HOOK_INTR,syscall)
    cpu.emu_start(entry,0,count=100000)
    assert exits==[status] and output==expected,(exits,output)

with tempfile.TemporaryDirectory() as tmp:
    root=Path(tmp)
    src=root/"main.nux"
    for code,expected,status in [(Path("weekday.nux").read_text(),b"Tuesday\n",0),
                                  ('func main(){assert(false,"stop");}',b"stop\n",1)]:
        src.write_text(code)
        for target,ext in [('windows-x86','exe'),('linux-i386','elf'),('macos-x64','macho')]:
            file=root/('app.'+ext)
            subprocess.run([sdk,'build',src,file,'--target',target],check=True)
            data=file.read_bytes()
            if ext=='elf':emulate(file,expected,status)
            elif ext=='exe':
                offset=struct.unpack_from('<I',data,60)[0]
                assert data[offset:offset+6]==b'PE\0\0\x4c\x01'
                p=subprocess.run([file],capture_output=True)
                assert p.returncode==status and p.stdout==expected
            else:
                assert struct.unpack_from('<II',data)==(0xfeedfacf,0x1000007)
                assert b'/usr/lib/libSystem.B.dylib' in data
                commands={}
                pos=32
                for _ in range(struct.unpack_from('<I',data,16)[0]):
                    cmd,size=struct.unpack_from('<II',data,pos)
                    commands[cmd]=data[pos:pos+size]
                    pos+=size
                assert 0x80000028 in commands # LC_MAIN
                assert struct.unpack_from('<I',commands[0x24],8)[0]==0xa0900
print("PE32 execution, ELF32 emulation and Mach-O inspection passed")
