# linux-x86_64.s — the launcher that ships in the Linux package
#
# A static ELF with no libc, no dynamic linker and no dependencies: three syscalls and an exit. That is the whole program,
# and it is written in assembly for the same reason `crt0` is — there is nothing underneath it to lean on.
#
# What it does: prints the version and the platform, and says where the toolchain lives and what to run next. A package
# whose `nux` binary is a shell script is a package that needs a shell; this one needs a kernel.
#
# Build: as --64 -o launcher.o linux-x86_64.s && ld -o nux launcher.o

    .set SYS_write, 1
    .set SYS_exit,  60

    .section .rodata
banner:
    .ascii "nux @VERSION@ (linux-x86_64)\n"
    .ascii "\n"
    .ascii "This package contains the standard library and the compiler sources.\n"
    .ascii "The compiler itself is built by the bootstrap:\n"
    .ascii "\n"
    .ascii "    nux self build          (see share/nux/docs/PORTING_GUIDE.md)\n"
    .ascii "\n"
    .ascii "Once the seed is pinned in bootstrap/stage0.lock, this launcher execs it.\n"
banner_end:

    .section .text
    .globl _start
    .type _start, @function
_start:
    # write(1, banner, banner_end - banner)
    mov $SYS_write, %rax
    mov $1, %rdi
    lea banner(%rip), %rsi
    mov $(banner_end - banner), %rdx
    syscall

    # exit(0)
    mov $SYS_exit, %rax
    xor %rdi, %rdi
    syscall

    .size _start, . - _start
