# miniOS

Educational 32-bit x86 kernel project for the Operating Systems course. The
kernel is built as a freestanding C/Assembly program, booted by GRUB, and
intended to run in QEMU.

## Current project modules

- `boot/`, `kernel/`, `cpu/`, and `drivers/`: boot, kernel entry, CPU support,
  and device I/O.
- `mm/`: physical frame allocation and initial paging support.
- `fs/`: in-memory virtual file system (RamFS).
- `shell/`: callback-driven interactive command shell.
- `proc/`: kernel threads, priority round-robin scheduling, synchronization,
  and deadlock detection/recovery.
- `docs/`: implementation and integration notes.

The kernel entry currently prints directly to VGA. The memory, filesystem, and
shell modules expose APIs but still need to be initialized and connected from
the kernel once the boot information and device drivers are ready.

## Build and run

The project Makefile expects GCC with 32-bit support, NASM, GNU ld, GRUB rescue
tools, xorriso, and QEMU. In Ubuntu/WSL, install the corresponding packages and
run:

```sh
make
make run
```

See [`docs/mm-vfs-shell.md`](docs/mm-vfs-shell.md) for module APIs, limits,
initialization order, and the integration contract with the other team members.
See [`docs/proc-sched.md`](docs/proc-sched.md) for the process and concurrency
module, scheduler hookup, synchronization API, and shell commands.
