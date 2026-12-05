"""Execute the linked Thumb object with simulated board hooks. Test tools only."""
import itertools
import os
from pathlib import Path
import subprocess
import sys

root = Path(__file__).resolve().parent
os.chdir(root)
sys.path.insert(0, str(root / "out/emutools"))
from elftools.elf.elffile import ELFFile
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_THUMB, UC_MODE_MCLASS, UC_HOOK_CODE
from unicorn.arm_const import (UC_ARM_REG_PC, UC_ARM_REG_LR, UC_ARM_REG_SP,
                               UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3, UC_ARM_REG_R12, UC_CPU_ARM_CORTEX_M4)

llvm = Path(os.environ.get("NUX_LLVM_BIN", Path(os.environ["ProgramFiles"]) / "LLVM/bin"))
compiler = sys.argv[1] if len(sys.argv) > 1 else "out/nux.exe"
subprocess.run([compiler, "object", "sensor.nux", "out/sensor.o", "--tiny",
                "--target", "cortex-m4"], check=True)
hooks = {"nux_device_read": 0x1800, "nux_device_write": 0x1810, "nux_exit": 0x1820}
subprocess.run([llvm / "ld.lld.exe", "-Ttext=0x1000", "-e", "nux_start",
                *[f"--defsym={k}={v+1}" for k,v in hooks.items()],
                "out/sensor.o", "-o", "out/sensor.elf"], check=True)
with open("out/sensor.elf", "rb") as stream:
    elf = ELFFile(stream)
    entry = elf.header.e_entry
    code = elf.get_section_by_name(".text").data()

peak = 0
cases = 0
for values in itertools.product((-1, 0, 17, 4095, 4096), repeat=3):
    for write_status in (0, -1):
        cpu = Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS)
        cpu.ctl_set_cpu_model(UC_CPU_ARM_CORTEX_M4)
        cpu.mem_map(0x1000, 4096)
        cpu.mem_write(0x1000, code)
        cpu.mem_map(0x20000000, 4096)
        top = 0x20001000
        cpu.reg_write(UC_ARM_REG_SP, top)
        reads, writes, exits = [], [], []

        def step(cpu, address, size, context):
            global peak
            peak = max(peak, top - cpu.reg_read(UC_ARM_REG_SP))
            if address not in hooks.values():
                return
            arg = cpu.reg_read(UC_ARM_REG_R0)
            if address == hooks["nux_exit"]:
                exits.append(arg)
                cpu.emu_stop()
                return
            if address == hooks["nux_device_read"]:
                reads.append(arg)
                result = values[arg]
            else:
                writes.append((arg, cpu.reg_read(UC_ARM_REG_R1)))
                result = write_status
            for reg in (UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3, UC_ARM_REG_R12):
                cpu.reg_write(reg, 0xabcdef00 + reg)
            cpu.reg_write(UC_ARM_REG_R0, result & 0xffffffff)
            cpu.reg_write(UC_ARM_REG_PC, cpu.reg_read(UC_ARM_REG_LR))

        cpu.hook_add(UC_HOOK_CODE, step)
        cpu.emu_start(entry | 1, 0, count=500)
        expected = [(0,x) for x in set(values) if 0 <= x <= 4095 and values.count(x) >= 2]
        if reads != [0,1,2] or writes != expected or exits != [int(not expected or write_status != 0)]:
            raise RuntimeError((values, write_status, reads, writes, exits))
        cases += 1
print(f"{cases} emulated runs passed. .text {len(code)} bytes, observed stack {peak} bytes excluding hooks.")
