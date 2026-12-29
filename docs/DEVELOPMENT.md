# Programming in PekOS

English · [Русский](ru/DEVELOPMENT.md)

Start with a Lua file. For C or a standalone `.d2` program, [install Peka Dev](#installing-the-tools). [Dev 0.8.1](../system/dev/package.app) requires [PekOS 1.6.0 or later](OS.md#updating-an-existing-installation). Use a machine with 16 MiB of RAM to build the system.

## Running Lua without Dev

Open Notepad, type `print("Hello, " .. (arg[1] or "World"))` and save it as `C:/hi.lua`. Type `C:/hi.lua Peka` in the terminal. You should see `Hello, Peka`. You can also run `S:/hi.lua World` from a Shared USB drive.

In Demo, choose the [palette](../system/os/apps/demo/src/palette.lua) and select **Make a copy**. Save it in Documents. In Notepad, change the starting color by replacing `local column, row = 9, 2` with `local column, row = 3, 5`. Press Ctrl + S. In Files, right-click your copy and choose **Run**. Double-click to read the source.

To open a window, put `-- @window` on the first line. See the [counter](../system/examples/dev/counter.lua) or the [GitHub client](../system/os/apps/demo/src/github.lua) in Demo. To launch by double-clicking, put [package.app](APPS.md#offline-installation) next to the source file and open the application folder.

When using an external editor, save in UTF-8. Both LF and CRLF work. An initial BOM is allowed.

The [Lua reference](../system/dev/README.md#guest-lua-sdk) covers windows, sound, files and input. For compiling C and building standalone Lua programs, you'll need Dev.

## Installing the tools

<img src="dev.png" align="left" width="56" alt="">

Type `install dev` in the terminal and press Y. On the desktop, you can get the same tools from [Applications](APPS.md). This installs the Code editor, C compiler, Lua packer, headers and libraries under `C:/apps/dev`.

Look for Peka Dev in the catalog and Code under My apps. The command `install dev` looks up `peka.dev` in the official catalog. The catalog supplies the URL and version.

| Location | Contents |
| --- | --- |
| `C:/apps/dev/bin` | `cc`, `ld`, `lua`, `make`, `mkdisk` |
| `C:/apps/dev/include` | SDK headers, including [desk.h](../system/sdk/include/desk.h) for windows |
| `C:/apps/dev/lib` | `libc.a` and licenses |
| `C:/ex` | C and Lua examples |

For offline installation, copy [dev.pek](https://pekaproject.github.io/PekOS/dev/dev.pek) to C, for example via Shared USB, and run `install C:/dev.pek`. The [Dev archive](https://pekaproject.github.io/PekOS/dev/PekaDev.zip) contains the same file and the `src` source folder.

If you have a **DEV** floppy, insert it and run `A:/setup`. Confirm with Y and eject the disk. The **SRC** floppy contains the system and tool sources.

## Writing and running a program

Open `C:/ex/hello.c` in Code, change the greeting and press F5. The editor saves the file, builds `hello.d2` in the same folder and runs it. F7 only builds. On a compiler error the editor highlights the line and leaves the full output in the terminal. The previous `hello.d2` stays intact.

Ctrl + K toggles comments on the current line or selected lines, using `//` for C and `--` for Lua. Ctrl + D duplicates the selection or current line.

`sum.lua` adds the numbers from 1 to 100. Try it as a script and as a separate program.

```bat
cd C:/ex
lua sum.lua 100
lua sum.lua -o sum.d2
sum 100
```

Both runs print 5050. You can now copy `sum.d2` to a computer without Dev.

Look in `C:/ex` for a [C window](../system/examples/desk/counter.c), [Lua counter](../system/examples/dev/counter.lua) and [synthesizer](../system/examples/dev/notes.lua). In the console, open the source with `edit hello.c`. F5 and F7 work there too.

## A project with several files

```text
cd C:/EX/PROJECT
make
hello
edit main.c
```

Change 10 to 15, save with F2 and exit with Esc. Run `make`. Only `main.o` and `hello.d2` change. Now `hello` prints 120. Editing `sum.h` rebuilds both modules. Running again without edits reports no changes.

The example [Makefile](../system/examples/dev/project/Makefile) uses one tab-indented command per rule. `$@` stands for the target, `$<` for the first input, `$^` for all dependencies and `$(CC)` and `$(LD)` for the commands. Use `make -f file target NAME=value` to select the project and variables, or `make -B` to force a rebuild. D2FS has no modification times. MAKE tracks fingerprints of inputs, commands and results in `.D2MAKE`. List headers explicitly. A project can have up to 512 rules, 48 variables, 128 dependencies per rule and 1,024 file names.

CC can build a single program. To try separate compilation and a library, build the same project by hand.

```text
cc -c main.c -o main.o
cc -c sum.c -o sum.o
ld -r sum.o -o sum.a
ld main.o sum.a --map hello.map -o hello.d2
```

## Sharing a program

You can copy a `.d2` file to a floppy and run it there. For programs with resources and an icon, make an [application folder](DESK.md#applications-and-tasks).

1. Open `C:/ex/window.c` in Code and press F7. Create a `mayak` folder, copy `window.d2` there and rename it `mayak.d2`.
2. Open `C:/ex/icon.c` in Code and press F5. You'll find `mayak.bmp` next to the source. You can also draw your own in Paint.
3. In Files, select `mayak.d2` and press Ctrl + P. Enter "Beacon", choose the BMP and click **Shortcut**. The folder now contains `package.app` with `entry=mayak.d2` and `icon.bmp`. A shortcut appears on the desktop.
4. For a new blank floppy, create D2FS with `format A:` and press Y. **Formatting erases the disk.** Copy the entire folder. On another computer, put it in `C:/apps`, eject the disk and choose Beacon in Applications. Only PekOS is needed on that machine.

To send the folder as one file, use `mkdisk --app mayak -o A:/mayak.pek`. On the second computer, open it in Files. To distribute [updates](APPS.md#packaging-your-own-program), add author and release information to `package.app`.

### Creating an image with MAKE

Run `make disk.img` in `C:/EX/PROJECT`. The MKDISK file list is in [disk.lst](../system/examples/dev/project/disk.lst). Each `file disk-name source` entry adds one file. Include data files as needed. For a boot disk, see `C:/SRC/DISK.LST`.

Insert a blank 1,440 KiB floppy and run `format A: /image disk.img`. **Y erases the entire floppy**. Esc cancels. Wait for completion. On the second computer, run `A:/HELLO`. You don't need Dev there.

Find [application](DESK.md#applications-and-tasks) resources next to the executable with `pek_resource` in C or `pek.resource` in Lua. Store user settings with `pek_profile` or `pek.profile`. The [SDK](SDK.md) covers paths, documents, clipboard and messages.

## Your own menu and kernel

With Dev installed, choose **PekOS > Console**. To replace the startup program, build the [menu](../system/examples/dev/menu.c).

```bat
cd C:/ex
cc menu.c -o menu.d2
menu
```

Keys 1 and 2 open Guide and Demo. Press 3 to start the desktop or 0 to exit. To make the menu permanent, replace the last line of [autoexec.bat](../system/os/autoexec.bat) with `C:/ex/menu.d2`. Keep `DESKTOP` for windowed programs. The menu opens them with `pek_window_session`. Hold Shift at boot to skip the script.

To start your own OS, try the [sample kernel](../system/examples/dev/boot/main.c). It uses just a text display and keyboard input. Its [Makefile](../system/examples/dev/boot/Makefile) builds with `-nostdlib` and [disk.lst](../system/examples/dev/boot/disk.lst) marks the entry point. Run the first two commands on the Dev machine. Insert a blank 1,440 KiB floppy before the last command. **Y erases the disk.**

```bat
cd C:/ex/boot
make
format A: /image boot.img
```

Restart, press F10 at the M1 logo and select FDD 0. Your kernel now displays its own title and handles keyboard input. The floppy boots on a machine without PekOS, too. To return to the hard drive, eject the floppy and restart. See [how the BIOS transfers control](https://github.com/PekaProject/Peka-Computer/blob/main/docs/KERNEL.md).

## Connecting a device

Run `dev` to list occupied sockets. In Lua, call `usb.open()` for the first available device. In C, include `<pek_usb.h>` and use `pek_usb_find`. The device defines the operations it accepts. See [USB](SDK.md#usb).

## Exchanging data between C and Lua

Install Dev on two computers on the same Wi-Fi or Ethernet network. In `C:/EX` run `lua reply.lua` on the first. On the second run `cc hello_net.c -o hello_net.d2` and `hello_net`. The C program broadcasts a packet and receives a reply from Lua. No internet connection is needed.

[Network calls in C and Lua](SDK.md#networking)

## Building PekOS inside PekOS

Transfer `src` from the Dev archive to `C:/` via Shared USB, or insert SRC and run `A:/setup`. Choose Console from the PekOS menu and open the system name header.

```bat
cd C:/src
edit os/version.h
```

Add `#define D2_OS_NAME "PekOS LAB"` at the top. Press F2, close the editor and run `make`. The first build can take several minutes. It produces the boot image `C:/src/out/os.img`.

Insert a blank 16 MiB disk. The next command erases it on confirmation.

```bat
format A: /image out/os.img
```

Boot a second computer from this floppy. Press F10 at the M1 logo and select FDD 0. Install on an empty hard drive and check the new name with `ver`.

## Rebuilding the tools

You can build each tool separately. Run these commands in `C:/src`.

| Command | Output in `C:/SRC/OUT` |
| --- | --- |
| `make -f cc.mk` | `CC.D2` and `LIBC.A` |
| `make -f tools.mk` | `CODE.D2`, `LD.D2`, `MAKE.D2` and `MKDISK.D2` |
| `make -f lua.mk` | `LUA.D2` |

The installed copies in `C:/apps/dev/bin` and `C:/apps/dev/lib` stay in place. To test the new compiler, run

```text
out/cc.d2 ../ex/hello.c -o out/test.d2
out/test.d2
copy out/cc.d2 out/mid.d2
make -B -f cc.mk CC=out/mid.d2
```

The last command rebuilds the C compiler using the one you just built. To build Lua with your own tools, run `out/make.d2 -f lua.mk CC=out/cc.d2 LD=out/ld.d2`. These projects use installed SDK headers in `C:/apps/dev/include`. Large sources split into a main file and included `.inc` files so each fits in the editor. After adding a module, update dependencies and `.lst` input lists.

## Updating Dev

Close Code, stop any builds and run `update dev` or choose **Applications > Updates > Check**. For a floppy, use `A:/setup`. If a signed release is installed, get later versions from the same source.

Your copies in `C:/ex` remain in place. The latest examples are in `C:/apps/dev/ex`. For a fresh copy of the sources, rename your `C:/src` folder and install SRC from a new disk.

[How CC, LD and Lua work](../system/dev/README.md)

## Debugging the system on the host

Run `task symbols` in PekOS. It writes listings to `build/symbols` and matching disk images to `build/media`. In the adjacent Peka-Standalone repository run `task build -- --media ../PekOS/build/media`. Then run `Peka boot --listing ../PekOS/build/symbols/kernel.lst --json`. Each listing matches one specific executable by SHA-256.
