# Panic Logger LKM

> Out-of-tree kernel module that hooks `panic` / `die` / `oom_kill_process`
> with kprobes and dumps CPU, process, registers and stack to dmesg/pstore
> **before** the kernel dies. One `.ko` per KMI, selected at boot by
> `uname -r`.

> [![Build](https://github.com/misaka5202/panic-logger-lkm/actions/workflows/build.yml/badge.svg)](https://github.com/misaka5202/panic-logger-lkm/actions/workflows/build.yml)

---

## Build

```sh
make KERNELDIR=/path/to/kernel
insmod src/panic_logger.ko period_sec=10
cat /proc/panic_logger
```

## Parameters

| Param | Default | Meaning |
|-------|---------|---------|
| `period_sec` | 30 | periodic status dump interval (0 = off) |
| `enable_regs` | 1 | dump registers on hook hit |

## KMIs

All arm64 GKI KMIs: `android12-5.10` … `android16-6.12`.

## License

GPL-2.0-only.
