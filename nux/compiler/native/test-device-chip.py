"""Execute the actual freestanding ESP32-C3 classifier in a CPU emulator."""
import subprocess
import sys
import tempfile
from pathlib import Path
sys.path.insert(0, "out/emutools")
from elftools.elf.elffile import ELFFile
from unicorn import Uc, UC_ARCH_RISCV, UC_MODE_RISCV32
from unicorn.riscv_const import UC_RISCV_REG_A0, UC_RISCV_REG_RA, UC_RISCV_REG_SP, UC_RISCV_REG_PC

sdk = Path("out/preview-26").resolve()
with tempfile.TemporaryDirectory() as tmp:
    obj = Path(tmp) / "classifier.o"
    subprocess.run([sdk/"nux.exe", "object", sdk/"examples/device_lab/classifier.nux", obj,
                    "--target", "esp32c3", "--tiny"], check=True)
    with obj.open("rb") as stream:
        elf = ELFFile(stream)
        symbol = elf.get_section_by_name(".symtab").get_symbol_by_name("nx_predict")[0]
        code = elf.get_section(symbol["st_shndx"]).data()
        entry = 0x10000 + symbol["st_value"]
    cpu = Uc(UC_ARCH_RISCV, UC_MODE_RISCV32)
    cpu.mem_map(0x10000, 8192)
    cpu.mem_write(0x10000, code)
    for x in [-2147483648, -1, *range(4097), 2147483647]:
        cpu.reg_write(UC_RISCV_REG_A0, x & 0xffffffff)
        cpu.reg_write(UC_RISCV_REG_RA, 0x10800)
        cpu.reg_write(UC_RISCV_REG_SP, 0x12000)
        cpu.emu_start(entry, 0x10800, count=200)
        expected = 0xffffffff if x < 0 or x > 4095 else int(x > 500)
        assert cpu.reg_read(UC_RISCV_REG_PC) == 0x10800 and cpu.reg_read(UC_RISCV_REG_A0) == expected, x
print("ESP32-C3 emulation passed for every 12-bit ADC reading and four out-of-range inputs")
