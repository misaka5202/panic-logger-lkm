# Panic Logger LKM

> Out-of-tree kernel module that hooks the kernel's panic / die / oom notifier
> chains and dumps CPU, process, and stack to dmesg/pstore **before** the
> kernel dies. One `.ko` per KMI, selected at boot by `uname -r`.

> [![Build](https://github.com/misaka5202/panic-logger-lkm/actions/workflows/build.yml/badge.svg)](https://github.com/misaka5202/panic-logger-lkm/actions/workflows/build.yml)

## About

Panic Logger LKM is a small, defensive kernel module for Android GKI devices.
When the kernel panics, oopses, or kills a process under OOM, it records a
detailed snapshot (CPU, pid/comm, stack trace, memory state) into the kernel
log and pstore, so the cause can be diagnosed after reboot instead of being
lost. It uses the kernel's official notifier chains rather than kprobes, so it
stays compatible across KMI versions and never hooks hot paths. Registration
failures are non-fatal and the module never blocks boot.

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

## KMIs

All arm64 GKI KMIs: `android12-5.10` … `android16-6.12`.

## License

GPL-2.0-only.
