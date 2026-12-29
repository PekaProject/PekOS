# C library

English · [Русский](ru/LIBC.md)

For computation and byte output through port 1, use `task cc` in D2 with the [base library](https://github.com/PekaProject/D2/blob/main/core/sdk/standalone/libc.c). For files and system calls, run `task cc` in PekOS to use the [extended library](../system/sdk/libc/libc.c).

## Building

`task deps` checks out the revisions in `peka.lock`. On first build, `task cc` prepares both variants for `i386-unknown-none`. The computer and OS headers go in `build/compiler/sdk`. The [base headers](https://github.com/PekaProject/D2/tree/main/core/sdk/include) and the library without OS support go in `build/compiler/d2-sdk`. Each includes `libc.bc` and the smaller `libc-int.bc`. The compiler takes `stdarg.h`, `limits.h`, `stdint.h` and `stddef.h` from Clang in freestanding mode. Native checks add `core/sdk/` and `computer/sdk/` to the search path so the host's standard headers stay in place.

`d2cc -c` keeps external references. When producing a `.d2` file the driver links user modules first, then imports missing functions and their dependencies from `libc.bc` through `llvm::Linker::Flags::LinkOnlyNeeded`. Use `-nostdlib` to skip the second step. D2IR built-ins and `d2_sys` work either way.

Save this as `example.c`, compile with `task cc -- example.c -o build/example.d2` and run `task run -- build/example.d2`.

```c
#include <stdio.h>
#include <stdlib.h>

int main(void) {
    int *values = calloc(32, sizeof(int));
    if (!values) return 1;
    values[7] = 42;
    printf("D2 %d\n", values[7]);
    free(values);
    return 0;
}
```

## Library functions

| Area | Support and limits |
| --- | --- |
| [Memory and strings](https://github.com/PekaProject/D2/blob/main/core/sdk/libc/bytes.inc) | `memcpy`, `memmove`, `memset`, `memcmp`, `memchr`, string length, copies, comparisons, substring search, `strcasecmp`, ASCII character classes and case. Bulk operations use `move` and `fill` and count against the execution budget |
| [Conversions](https://github.com/PekaProject/D2/blob/main/core/sdk/libc/numbers.inc) | `atoi`, `atol`, `strtol` and `strtoul` for 32-bit numbers with bases 2-36 or automatic detection, `abs`, `labs`, `sqrt`, `fabs`, `rand` and `srand`. Without an OS, `getenv("HOME")` returns `.` and other names are absent |
| [Floating point](https://github.com/PekaProject/D2/blob/main/core/sdk/libc/numbers.inc) | `strtod` and `atof` support a fractional part and decimal exponent, keeping up to 16 significant digits. Very long strings may round incorrectly. No hexadecimal input, `inf` or `nan` |
| [Math](https://github.com/PekaProject/D2/blob/main/core/sdk/include/math.h) | `sqrt fabs sin cos tan atan atan2 pow floor ceil`. Angles in radians |
| [Jumps](https://github.com/PekaProject/D2/blob/main/core/sdk/include/setjmp.h) | A 528-byte `jmp_buf`, `setjmp` and `longjmp` within the active call chain. Restores the C stack pointer with the registers |
| [Heap](https://github.com/PekaProject/D2/blob/main/core/sdk/libc/heap.inc) | `malloc`, `calloc`, `realloc` and `free`. First fit with 16-byte alignment, splitting and coalescing. A failed allocation returns `NULL` and sets `ENOMEM`. A failed `realloc` preserves the original block |
| [Output](https://github.com/PekaProject/D2/blob/main/core/sdk/libc/format.inc) | `printf`, `fprintf`, `sprintf`, `snprintf` and `va_list` variants. Supports `d i u o x X c s p %%`, width, precision, `*`, flags `- + space 0 #` and integer modifiers `hh h l ll z`. `snprintf` returns the full length without the final zero. `f e g F E G` support precision up to 64 and round ties to even. No `%a` or `%n` |
| [Input](https://github.com/PekaProject/D2/blob/main/core/sdk/libc/scan.inc) | `sscanf`, `fscanf`, integers up to 32 bits, decimal `%f` and `%lf`, `%s`, `%c`, `%[...]`, field widths and assignment suppression. Set a width for input strings, leaving a byte for the terminator |
| [Streams](../system/sdk/libc/io.inc) | `fopen` with `r w a`, `b` and `+`, `fread`, `fwrite`, positioning, EOF and error flags. When run directly, `stdout` and `stderr` use the serial port and `stdin` is empty. A PekOS process gets terminal streams |
| Termination | `exit` and return from `main` flush pending output. `_Exit` exits without flushing. `abort` triggers `fault / trap`. No `atexit` handlers |

The heap starts at the first aligned address after global objects and reserved buffers and ends at the start of the C stack. During final linking, d2cc replaces `__d2_heap_base` and `__d2_heap_size` with constants. On a small machine, account for the `--stack` reserve. See the [ABI](https://github.com/PekaProject/Peka-Computer/blob/main/docs/ABI.md).

## Output buffering

Writes are immediate by default. For many small writes, call `setbuf(f, buffer)` before using the stream. The program owns the `BUFSIZ` buffer (1024 bytes) and must keep it alive until close. `setbuf(f,NULL)` restores immediate writes. Check the results of `fflush` and `fclose`. Seeking or reading through the same stream also flushes pending data. Call `fflush` before mixing `FILE` operations with descriptor access.

If the program imports `setbuf` from libc, d2cc inserts a call to `__d2_flush_output` before the return from `main`. An explicit `exit` does its own flushing. `abort` and `_Exit` make no such guarantee.

## Files in PekOS

The [system call layer](../system/sdk/libc/system.inc) checks for a guest kernel once via port 33. Under [PekOS](OS.md), file operations including `mkdir` and `rename` use [D2FS](D2FS.md). Each program has 32 descriptors including standard streams. Reads and writes use chunks of up to 32 KiB. On the first scan, `fscanf` reads the entire file into application memory. Later `fgetc`, `fread` and `read` calls on the descriptor use the same copy and position. A write discards that copy. For large files, read in chunks with `read` or `fread`.

For sequential reads from a disk file in `"r"` mode, give `setbuf` a `BUFSIZ` buffer before the first read and keep it alive through `fclose`. The position accounts for unread buffered bytes. This lets `fgets` read lines without a kernel call per character. On PekOS, `getenv` reads the [process environment](OS.md#terminal).

A foreground program can read console lines and print text. Background jobs receive end of input and leave the display alone. Get the argument string with `d2_arguments` in [d2_os.h](../system/sdk/include/d2_os.h).

## Files and resources without a kernel

The [file layer](../system/sdk/libc/files.inc) supports `open`, `read`, `write`, `lseek`, `close`, `access`, `stat`, `fstat`, `unlink` and `remove`. There are 48 entries and 32 descriptors including standard streams. A name of up to 255 bytes is the key. A leading `./` is ignored. There is no directory traversal. `mkdir` returns `ENOSYS`. Files live until deletion or the end of the instance. Each open gets an independent position.

[`d2_mount(path, data, size)`](../system/sdk/include/d2fs.h) exposes a guest RAM buffer as a read-only file without copying. Keep the buffer alive until `d2_unmount(path)` succeeds. With open descriptors, unmount returns `-1` and `EBUSY`. A mount grants no access to the host's disks, environment or network.

`d2_mount_resource(path, id)` names a resource attached by the host using `pc:attach(id, data)`. The guest initially receives only the size. `read` and `fread` request up to 64 KiB at a time through [ports 6 and 7](https://github.com/PekaProject/Peka-Computer/blob/main/docs/ABI.md) and can stop at EOF. Seeking, independent descriptors, `stat` and `fstat` are available. Writing or deleting fails with `EACCES`. Unmounting the name leaves the resource attached on the host. `fscanf` returns `EOF` and `ENOSYS` for a resource. Read the text into RAM and use `sscanf` instead.

`task test:cc` runs the [library cases](../system/tests/cases).
