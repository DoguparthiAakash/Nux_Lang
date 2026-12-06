# Functions and resource control

## Windows native runs

    nux run functions.nux --limited
    nux run functions.nux --memory-mib 32 --processes 1 --timeout-ms 2000

Any limit flag enables all three limits. The defaults are 64 MiB total
committed job memory, one active process including the program itself,
and 5000 milliseconds of elapsed time. Override each with a positive
integer. With no flags the previous unrestricted behavior remains.

Compilation happens first. Windows starts the native program suspended,
assigns it to a Job Object and resumes it only after assignment succeeds.
A timeout terminates the job and returns 124. Closing the job terminates
remaining children. Over-budget allocations or process launches can fail.
Peak committed memory is reported on normal completion. Commit measures
virtual memory backed by RAM or paging space, not total resident memory.

Limits apply only to nux run file.nux on Windows. They do not constrain
compilation, Bonfort runs, Nuxe, external services or saved executables.
They do not restrict files, network access or privileges. Run trusted
code only. For heap-free code add --tiny.

## Ownership and calls

A complete return expression may forward a mutable call. Mutable calls
remain forbidden within larger expressions. Borrowed parameters require
an exact type. Duplicate parameter names fail even in unused generic
functions. Recursion remains unsupported.

Return a fresh string expression, move a mutable string or clone a
borrowed string. Returning a bare string variable is rejected. The caller
owns the result. Normal scope exits and early returns clean up local
owned values. See functions.nux.

## Resource planning in Nux

Import resources, or use arena, quota and planner separately.
worker_count(0,cores,tasks,memory,per_worker) selects the largest feasible
count. An explicit request returns zero if infeasible. Use consistent
memory units. reserve_block plans aligned offsets without allocating.
acquire_units and release_units return checked accounting records. Check
.ok before using results. These functions do not start threads or enforce
OS quotas. See resources.nux.

## All supported profiles

    nux object chip.nux chip.o --target unknown

This builds each profile listed by nux targets, including hosted and
freestanding profiles. Omit chip.o to use the source folder and name.
Outputs go under chip_targets/<profile>/chip.o or chip.obj on Windows
targets. targets.tsv lists the LLVM triple, CPU, features, status and
relative file path. Each target uses its usual settings. Add --tiny
to require heap-free code across the entire build.

A failed profile does not prevent other builds. The command keeps
successful objects and returns a nonzero exit code if any build failed.
Choose a fresh output name for each build. Existing folders are protected.

## One freestanding profile

    nux object chip.nux chip.o --target unknown --isa rv32i
    nux object chip.nux chip.o --target cortex-m33 --tiny

With --isa, unknown mode selects one profile and forces --tiny.
It also supports check and inspect in this single-profile mode.
Neither mode detects hardware or generates an unsupported instruction set.

riscv32-none enables M, A and C extensions. rv32i and rv64i use base
integer profiles. Check CPU extensions, ABI and endianness before use.

The output is a relocatable object. Supply startup code, memory layout,
linking and any required runtime hooks or compiler helpers for your
board. Only profiles listed by nux boards have built-in firmware startup.
New profiles were verified by inspecting ELF architecture and width.
They have not been tested on physical devices.
