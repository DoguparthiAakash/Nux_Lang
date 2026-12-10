from pathlib import Path
import random,subprocess,sys,tempfile
sys.path.insert(0,"out/emutools")
from unicorn import *
from unicorn.riscv_const import *
from unicorn.arm_const import *
from elftools.elf.elffile import ELFFile
sdk=Path('out/preview-26/nux.exe').resolve()
rng=random.Random(19)
with tempfile.TemporaryDirectory() as temp:
    obj=Path(temp)/'test.o'
    for profile in ('rv32i','rv64i','riscv32-none','cortex-m0','cortex-m7','cortex-m33'):
        subprocess.run([sdk,'object','chip.nux',obj,'--target','unknown','--isa',profile],check=True)
        with obj.open('rb') as file:
            elf=ELFFile(file)
            symbol=elf.get_section_by_name('.symtab').get_symbol_by_name('nx_mix')[0]
            text=elf.get_section(symbol['st_shndx']).data()
            entry=0x10000+symbol['st_value']
        arm=profile.startswith('cortex')
        if arm:
            cpu=Uc(UC_ARCH_ARM,UC_MODE_THUMB|UC_MODE_MCLASS)
            a,b,ra,pc=UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_LR,UC_ARM_REG_PC
        else:
            cpu=Uc(UC_ARCH_RISCV,UC_MODE_RISCV64 if profile=='rv64i' else UC_MODE_RISCV32)
            a,b,ra,pc=UC_RISCV_REG_A0,UC_RISCV_REG_A1,UC_RISCV_REG_RA,UC_RISCV_REG_PC
        cpu.mem_map(0x10000,4096)
        cpu.mem_write(0x10000,text)
        for i in range(100):
            x,y=rng.getrandbits(32),rng.getrandbits(32)
            cpu.reg_write(a,x)
            cpu.reg_write(b,y)
            cpu.reg_write(ra,0x10800+int(arm))
            cpu.emu_start(entry,0x10800,count=100)
            assert cpu.reg_read(pc)==0x10800
            assert cpu.reg_read(a)&0xffffffff==((x<<3)^y)&0xffffffff
        print(profile,'100 emulated calls passed')
