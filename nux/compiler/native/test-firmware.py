"""Boot linked images directly from their vectors. No simulated runtime calls."""

import sys
import struct
import subprocess
from pathlib import Path
from tempfile import TemporaryDirectory

base = Path(__file__).resolve().parent
sys.path.insert(0, str(base / "out/emutools"))
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_THUMB, UC_MODE_MCLASS
from unicorn.arm_const import UC_ARM_REG_SP, UC_CPU_ARM_CORTEX_M3, UC_CPU_ARM_CORTEX_M4
from elftools.elf.elffile import ELFFile

compiler = (
    Path(sys.argv[1]).resolve()
    if len(sys.argv) > 1
    else base / "out/preview-21/nux.exe"
)
flash, ram = 0x08000000, 0x20000000
with TemporaryDirectory() as temp:
    work = Path(temp)
    for board, cpu, size in [
        ("stm32f401re", UC_CPU_ARM_CORTEX_M4, 96 * 1024),
        ("stm32f407vg", UC_CPU_ARM_CORTEX_M4, 128 * 1024),
        ("stm32f103c8", UC_CPU_ARM_CORTEX_M3, 20 * 1024),
    ]:

        def build(src, ext="bin", valid=True):
            image = work / ("test." + ext)
            result = subprocess.run(
                [compiler, "firmware", src, image, "--board", board],
                capture_output=True,
            )
            assert (result.returncode == 0) == valid, result.stderr
            return image

        def boot(raw, vector=1):
            vectors = struct.unpack_from("<%dI" % {20:59,96:101,128:98}[size//1024], raw)
            assert vectors[0] == ram + size
            pc = vectors[vector]
            assert pc & 1 and flash + len(vectors)*4 <= pc < flash + len(raw)
            emu = Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS)
            emu.ctl_set_cpu_model(cpu)
            emu.mem_map(flash, 65536)
            emu.mem_write(flash, raw)
            emu.mem_map(ram, size)
            emu.mem_write(ram, bytes([0xA5]) * size)
            emu.reg_write(UC_ARM_REG_SP, vectors[0])
            emu.emu_start(pc, 0, count=200000)
            return struct.unpack("<III", emu.mem_read(ram, 12))

        raw = build(base / "boot.nux").read_bytes()
        assert boot(raw) == (0, 0x1256, 175)
        assert boot(raw, 3)[0] == 2
        with build(base / "boot.nux", "elf").open("rb") as file:
            elf = ELFFile(file)
            assert elf.header.e_machine == "EM_ARM"
            assert not [
                s.name
                for s in elf.get_section_by_name(".symtab").iter_symbols()
                if s.name and s.entry.st_shndx == "SHN_UNDEF"
            ]
        assert boot(build(base / "embedded.nux").read_bytes())[0] == 0
        case = work / "case.nux"
        case.write_text("""func main(){
            var a:[u32;256]=[0;256];
            volatile_write32(0x20000004,255);
            let index=volatile_read32(0x20000004);
            a[index]=42;
            var b=a;
            assert(b[0]==0 && b[255]==42);
        }""")
        assert boot(build(case).read_bytes())[0] == 0
        for code in (
            "assert(false);",
            "volatile_write32(0x20000001,5);",
            "volatile_read8(0);",
        ):
            case.write_text("func main(){" + code + "}")
            assert boot(build(case).read_bytes())[0] == 1
        for code in ("println(1);", "device_read(0);", "var b=buffer();"):
            case.write_text("func main(){" + code + "}")
            build(case, valid=False)
        print(board, len(raw), "bytes, boot, library and fault tests passed")

