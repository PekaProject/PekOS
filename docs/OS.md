# PekOS

English · [Русский](ru/OS.md)

Boot `install.img` from [PekOS.zip](https://pekaproject.github.io/PekOS/pekos/PekOS.zip). To look around first, press Esc in the installer and try `dir A:/` or `type A:/README.TXT`. Run `A:/setup` to return to the installer.

## First boot

On an empty hard drive, press Enter, then Y to confirm. Wait for the copy to finish, eject the floppy and select **Restart**.

If you see the installer again, check the floppy drive. You can also press F10 at the M1 logo and select the hard drive.

PekOS starts the [desktop](DESK.md). With the [default shortcuts](../system/os/home/config/keys.ini), F1 opens a terminal and Ctrl + E opens Files. The PekOS menu lets you shut down, restart or switch to the console. Type `desk` to bring the desktop back.

## If an application won't start

Package verification never launches the program. A game can install successfully even if the computer has too little RAM to play it.

- For a RAM error, compare the required and available amounts. Close other programs or add RAM.
- If several computers share a memory pool and the pool is full, shut down an idle machine. Adding RAM to one computer won't raise the shared limit.
- For a disk space error, free space on the affected volume. A directory can also reach its [entry limit](D2FS.md#format).

## Updating an existing installation

Save your work and back up the disk. Shut down from the PekOS menu before upgrading the virtual machine. D2H6 can't resume D2H5 sessions. Files on the hard drive survive the change.

Since version 1.7.0, PekOS gets updates from `pekaproject.github.io/PekOS`. To switch from the old channel, [update once from a floppy](#updating-from-a-floppy).

### Online updates

The computer needs HTTPS access to `pekaproject.github.io`.

Open **PekOS > About > Updates**. Check the version and download size, then choose **Update**. Save your work and **restart the virtual computer**. You can install applications again after the restart.

In a terminal, `update --check` checks for a newer version and `update` offers to install it. Neither runs automatically at boot or while the machine is idle.

If the connection drops, run the update again. PekOS keeps verified parts in `C:/temp`. Leave room for both the image and a second copy of the system files. An invalid signature stops the update before installation.

### Updating from a floppy

Use `install.img` from [PekOS.zip](https://pekaproject.github.io/PekOS/pekos/PekOS.zip).

Insert the floppy, restart, press F10 at the M1 logo and select FDD 0. For a D2FS 3 disk, the installer offers three choices.

- **Update PekOS** replaces system files and keeps documents, games, preferences and `autoexec.bat`. It skips built-in programs you've removed.
- **Restore system files** also restores missing programs and replaces modified files from the distribution.
- **A clean install erases everything on drive C.**

Eject the floppy and restart. Type `ver` to check the installed version.

You can also run `update A:` from the installed system. Leave enough room on the hard drive for a second copy of the system files. If the update fails before the new boot record is ready, boot the previous system and try again.

Update Peka Dev, games and other catalog entries from [Applications](APPS.md).

## Terminal

Try `dir` or `ls` to list files and `type` or `cat` to read one. Type `help` for a command list or `help copy` for details on a single command.

```bat
cd C:/home/documents
echo First entry > note.txt
echo Second entry >> note.txt
type note.txt
edit note.txt
```

In the editor, F2 saves the file, F4 changes its name, Ctrl + F searches and F3 repeats the search. Esc closes the editor. The `del` command deletes files immediately, bypassing the Trash.

PekOS displays paths with forward slashes and accepts both `/` and `\`. Quote names containing spaces. Press Tab to complete a name and Tab again to list matches. Use Up and Down for command history and Ctrl + C to interrupt a command.

Press Ctrl + R and type part of a line to search the last 12 commands. Repeat Ctrl + R to find another match. Enter puts the command on the line for editing. A second Enter runs it. Esc restores your draft.

`dir`, `type`, `copy` and `del` accept `*` and `?` in file names. Try `copy *.txt A:/` to copy several files to a floppy. If a name is taken, `copy` leaves the existing file alone.

`&&` runs the next command only if the previous one succeeded. `|` sends output to the standard input of the next stage. For example, `find` with no filename reads from the pipe and returns 1 when there are no matches.

```bat
dir C:/bin | find "shell" > programs.txt
type programs.txt && echo OK
```

Stages run in sequence. Up to 2 KiB fits in memory. For larger output the shell creates a temporary file on drive C and removes it after reading. An error stops the chain. Use `>` or `>>` on the last stage of a pipe. Inside quotes, `|` and `&&` are literal text.

### Scripts and startup

Run `edit greet.bat`, enter the following lines and press F2.

```bat
@echo off
echo Hello, %1! >> C:/home/log.txt
```

Run `greet World` to append a line to the log. Read it with `type C:/home/log.txt`. See `help bat` for the full syntax.

At boot the shell reads [C:/autoexec.bat](../system/os/autoexec.bat), which sets `PATH` and starts the desktop. To find a command, the shell checks the current directory, then `C:/apps/dev/bin`, `C:/bin` and `C:/apps`. You can omit `.d2` and `.bat`.

You can also [start your own menu](DEVELOPMENT.md#your-own-menu-and-kernel). If you make a mistake, hold Shift at boot to skip the script and run `edit C:/autoexec.bat`.

## Your own program

Use [Dev](DEVELOPMENT.md) to write programs inside PekOS. To compile [hello.c](../system/examples/os/hello.c) on the host and put it on a floppy, run these commands from the repository root.

```sh
task cc -- system/examples/os/hello.c --ram 262144 -o build/hello.d2
task volume -- create build/data.img --medium data --add GAMES/HELLO.D2=build/hello.d2
```

Mount `build/data.img` in a running PekOS system and type `A:/games/hello`. To keep it on the hard drive, use `copy A:/games/hello.d2 C:/apps`.

A floppy installer is an ordinary program, `A:/setup.d2`. You can also distribute a disk without one. The command `install A:` copies the directory tree to the hard drive, skipping `setup.d2` and `readme.txt` at the root and replacing files with matching paths.

## How programs start

The [BIOS](https://github.com/PekaProject/Peka-Computer/blob/main/docs/BIOS.md) reads the D2B1 record and starts `sys/kernel.d2`. The kernel mounts the volume and hands off to [init.d2](../system/os/init.c). On a floppy, init opens the [installer](../system/os/setup.c). On a hard drive it starts [shell.d2](../system/os/shell.c) with `/auto`.

The kernel gets 2.5 MiB, init 64 KiB and the shell 128 KiB. On a 16 MiB machine with an available shared pool, this leaves 13,632 KiB for the next program. Its image has to fit in the free part of the kernel heap during loading.

Init and the shell take two of the 16 contexts. When the shell starts a program it yields the terminal and waits for an exit status. A foreground program can spend up to 262,144 work units per slice. A background program gets up to 32,768 and has no direct access to input, display or sound.

The kernel runs [D2FS](D2FS.md). The M1 sees sector reads and writes. For a `.lua` file, the [kernel](../system/os/process.c) loads `bin/lua.d2` from the boot volume and passes it the path and arguments. The interpreter gets its own process with the same [system calls](SDK.md) as a C program.

The active shell or the installer reads short power button presses via `D2_POWER`. If a press arrives during command entry, the line editor returns `D2_POWER_PRESSED`. The installer can poll the button and power down the computer.

### Files

PekOS assigns drive letters to Shared USB volumes. Run `dev` to see the letters and media IDs. For example, `copy S:/main.c C:/main.c` copies source to the hard drive. Use `copy C:/main.d2 S:/main.d2` to put the executable back on the USB drive. If a letter now points to another volume, save open documents under new names on the intended drive.

Each process has its own working directory and file descriptors. Swapping a floppy invalidates its open descriptors. Multiple readers can share a file. A writer needs exclusive access. You can't format a disk if any process has a file open there or uses it as its working directory.

When replacing a file up to 256 KiB, the old contents stay available until `fflush` or close. If the program crashes before then, the new version is lost. The kernel writes larger files in chunks. See [Files in PekOS](LIBC.md#files-in-pekos).

For undo, `D2_RENAME_EXACT` accepts a media generation in `fd` and a volume revision in `pos`. If `fd` is nonzero, the kernel checks both values before renaming and returns `FS_CHANGED` on a mismatch.

## Process communication

Functions in [d2_os.h](../system/sdk/include/d2_os.h) call the kernel through [ports 32 and 33](https://github.com/PekaProject/Peka-Computer/blob/main/docs/KERNEL.md#kernel-ports).

- `d2_exec(name,args,0)` waits for the program and returns its exit status.
- `d2_run(name,args,0,buffer,capacity)` also captures the first `capacity-1` bytes of combined stdout and stderr, then adds a terminating zero. The buffer limit is 2048 bytes. The last UTF-8 character may be incomplete.
- For interactive input, use `D2_STREAM` with a `D2_CALL_MAX` buffer. The [terminal handler](../system/os/stream.c) accepts output fragments and input requests. `D2_ANSWER` sends the reply. A message holds up to 32 KiB.
- `d2_clip_set` and `d2_clip_get` transfer up to 32 KiB through the PekOS clipboard. The session owner and its child clients share it.

### Messages

`d2_start_linked(name,args)` returns a positive PID or a negative error. The parent addresses the child by PID. The child uses 0 for the parent. Each direction holds one unread message of 1 byte to 32 KiB. The link starts with 2 KiB of space. For larger messages the kernel holds an extra buffer until the receiver reads the message or the link closes. Calls never block other tasks.

The kernel can reuse a PID immediately. When stopping a task, pass the `instance` from `d2_job_info` along with the PID to `D2_STOP`. A stale instance returns `FS_CHANGED`. If a launch returns a familiar PID, drop the old binding and event queue without sending a stop request. This is how the [desktop](../system/desk/client.c) recognizes a fresh launch after `kill`.

| Call | Result |
| --- | --- |
| `d2_post(peer,data,n)` | 0 on success, -16 if the previous message is unread, -22 for an invalid length |
| `d2_receive(peer,buf,capacity)` | Bytes read, 0 if empty. On -36, grow the buffer and try again. The message stays queued |
| Both | -2 with no link. If the child crashes, the parent can receive a `D2_FAULT_*` error. The kernel discards queued messages |

Data passes through a checked buffer on port 33. A pointer into one process can't serve as a buffer for another. See the [window protocol](DESK.md#window-protocol) for an example.
