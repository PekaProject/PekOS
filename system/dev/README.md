# Peka Dev

English · [Русский](README.ru.md)

The [Dev tools](../../docs/DEVELOPMENT.md) run inside PekOS. You can use the compiler, assembler, linker and Lua on a computer without Clang.

[Code](code/code.c) and Notepad share the [document editor](../desk/edit/pages.c). The [disassembler](../../docs/DEVELOPMENT.md#d2ir-disassembler) uses the same instruction table as CC and ASM. It indexes function boundaries and keeps instruction offsets for the selected function.

`cc.d2` uses the XCC preprocessor and C parser. The backend writes D2O1 objects and `ld.d2` links them into a D2IR program. Preparing the SRC disk generates the instruction table from [isa.lua](https://github.com/PekaProject/D2/blob/main/core/vm/isa.lua).

For builds on the host, use [d2cc](https://github.com/PekaProject/D2/blob/main/docs/D2CC.md).

## Building the disks

Run `task dev:build` from the repository root. You'll need the [d2cc dependencies](../../README.md), Python, LuaJIT and a host C compiler for the volume tool. Once `task deps` has fetched the pinned sources, the build can run offline. [development.py](../tools/development.py) builds the first CC with d2cc. This CC runs under PekOS and creates `LIBC.A` from the [SDK sources](https://github.com/PekaProject/D2/tree/main/core/sdk/libc). The remaining bootstrap tools are built by d2cc.

[dev_sources.py](../tools/dev_sources.py) prepares projects for the SRC disk. Host and guest builds share target definitions in [system.py](../tools/system.py). To fit the editor, large C files split between functions outside conditional blocks. You can edit resource sources as text in the guest. Pass a list to LD as `@name.lst`. Programs read arguments through PekOS without invoking a host shell.

The compiler and linker write a temporary file on the same volume as the output. When the write succeeds, a single [D2FS](../../docs/D2FS.md) operation replaces the directory entry. A failed build leaves the previous result intact. Power loss and command cancellation have separate checks.

## C and linking

[front.c](cc/front.c) sets up ILP32, headers and built-ins. The preprocessor runs in memory. [gen.c](cc/gen.c) walks the syntax tree, [emit.c](cc/emit.c) manages registers and frames, and [invoke.c](cc/invoke.c) prepares calls. Local scalars can stay in registers when no code takes their address. Addressable data and temporary copies go on the checked stack. The translation unit keeps its memory arena until process exit.

- `cc -E` prints preprocessed output. `-I` adds a search path, `-D` defines a macro and `-U` undefines it. Installed headers live in `C:/apps/dev/include`.
- `--symbols` writes a `.map` next to the executable. It only replaces maps with a generated header. Code verifies the image size and checksum before using the names. An explicit `--map file` takes precedence and writes a map without a header.
- `cc -c` compiles one C file. Without `-c`, you can add objects or libraries. `ld -r` combines modules into an archive. The default library is `C:/apps/dev/lib/LIBC.A`. Use `--lib` for your own or `-nostdlib` to omit the standard library.
- `--ram` and `--stack` take bytes. `--kind`, `--title` and `--icon` set the D2AP record. For a single C file, start with `// @window` or `// @fullscreen`. An explicit `--kind` takes precedence.
- The entry point is `int main(void)`. Read arguments with `d2_arguments`. The [ABI](https://github.com/PekaProject/Peka-Computer/blob/main/docs/ABI.md) describes the stack and memory. A 64-bit integer travels as low and high words. A hidden first argument carries the destination for a 64-bit or structure result. Variadic functions receive the address of packed extra arguments. Indirect calls use the `calli` signature.
- CC accepts a subset of C. Don't assume full C11, variable-length arrays or Clang extensions. Complex expressions can exhaust 64 registers. Split functions larger than 4096 instructions. Headers that rely on compiler details differ between CC and Clang.

### D2IR assembler

[ASM](asm.c) reads [`.asm` files](../../docs/DEVELOPMENT.md#d2ir-assembler) twice. The first pass collects function signatures, register types and labels. The second emits D2O1 sections through the [writer](object.c) shared with CC. [LD](ld/link.c) checks calls across modules. When ASM links directly, it keeps line numbers in memory for diagnostics.

### D2O1 format

Values are little-endian. Strings end in a zero byte. An empty name ends a module. An `.a` archive concatenates complete modules. These `.o` files are incompatible with d2cc LLVM bitcode and host library archives.

| Field | Contents |
| --- | --- |
| Start | Four bytes `D2O1` |
| Section | Symbol name, 8 flag bits, three 32-bit quantities for RAM size, file size and reference count |
| Body | Data with trailing zeros removed or one D2IR function |
| Reference | 32-bit offset in the body followed by a name. If the high bit is set, replace a 16-bit function number. Otherwise add the address to the existing 32-bit value |
| End | A zero byte in place of the next name |

[Flags](object.h) from the low bit up mark code, a local name, screen memory, a v3 requirement, a v4 requirement and a weak definition. [LD](ld/link.c) reads sections, follows dependencies from `main`, assigns function numbers and places initialized and zero-filled data. A local reference resolves in its own module first. An unresolved symbol or two strong definitions stop the build. `@heap`, `@space` and `@limit` give the heap base, available size and top of RAM. Only reachable sections enter the final D2IR image. The VM loads that image with the usual checks. It never reads the object files.

## Lua

PekOS has included Lua 5.1.5 since version 1.5. Running `main.lua` starts `bin/lua.d2` with the source path and a 1,536 KiB process. Keep the source, modules and resources on disk.

In Dev, `lua main.lua -o main.d2` builds a standalone program. [pack.c](lua/pack.c) copies the runtime from the running tool and adds up to 256 KiB of serialized code. The resulting program gets 4 MiB. Transfer modules and data files separately.

[loop.c](lua/loop.c) translates numeric `for` loops into extra D2IR functions. It handles arithmetic, negation, comparisons with one conditional assignment and numeric array reads at a variable index. A hole, fractional index or unexpected type restarts the loop in Lua. Intermediate values stay in registers until successful exit. The interpreter handles table writes and function calls.

An image can accelerate up to 64 loops. Each loop body can contain up to 128 Lua instructions. A D2IR function has up to 64 registers. Pass `--plain` to disable translation. Running source directly also skips it.

Read arguments through `arg` and `...`. The runtime provides base functions, coroutines, `table`, `string`, file I/O and part of `math`. The `os` module exposes `clock`, `time`, `remove`, `rename` and `exit`. `require` checks the directory of the script or compiled `.d2` first, then `?.lua`, `?/init.lua` and `C:/lib/?.lua`. Host libraries, external processes, the debug library and loading arbitrary binary Lua chunks are unavailable.

### Guest Lua SDK

[Implementation](lua/sdk.c) · [net](lua/network.c) · [Network calls in C and Lua](../../docs/SDK.md#networking) · [Window example](../examples/dev/counter.lua) · [Sound and video](../examples/dev/notes.lua)

| Call | Result |
| --- | --- |
| `d2.millis()`, `d2.sleep(ms)` | Time and delay in milliseconds |
| `d2.key()`, `d2.keys()`, `d2.mouse()` | Input. Mouse events give x, y, buttons and wheel |
| `d2.clear(rgb)`, `d2.rect(x,y,w,h,rgb)`, `d2.present()` | 320×200 frame. Colors use `0xRRGGBB` |
| `d2.command_key(code)` | Map a shortcut from a Russian layout to the Latin key. Keep the original `d2.key()` result for text input |
| `d2.mic_open()`, `d2.mic_info()` | Request [PCM input](https://github.com/PekaProject/Peka-Computer/blob/main/docs/DEVICES.md#pcm-input), check sample rate, channel count and dropped frames. Rate 0 means permission is pending |
| `d2.mic_read(n)`, `d2.mic_close()` | Receive up to n S16LE frames as a byte string, close the input. Check for negative error codes |
| `d2.note(pitch,ms,volume)` | FM note. Pitch and volume range from 0 to 127. Default volume 80 |
| `desk.begin(title,w,h[,flags])` | Start a window description. Width 160-628, height 48-338. Add flags `desk.ON_CLOSE`, `desk.ON_FOCUS`, `desk.TRACK` and `desk.DIRTY` as needed |
| `desk.label(x,y,text,color)`, `desk.button(id,x,y,w,text)`, `desk.rect(x,y,w,h,color)` | Draw controls in the PekOS palette |
| `desk.show()`, `desk.poll()` | Send a window, poll for an event, value and coordinates. Call `d2.sleep` while idle |
| `desk.add(kind,id,x,y,w,h,text,color)` | Add a label, background or other item from [desk.h](../sdk/include/desk.h). Omit the `DESK_` prefix for constants, for example `desk.CAPTION` |
| `desk.control(kind,id,x,y,w,text,value)`, `desk.resize(minw,minh)` | Add a stateful control, set the minimum window size |
| `desk.clip(text,cols,skip)`, `desk.lines(text)`, `desk.istext(bytes)` | Clip at UTF-8 boundaries, count lines, validate text |
| `desk.bitmap(x,y,w,h,cols,rows,bytes,illustration)` | Present the window with an image in place of `desk.show()`. One palette byte per pixel, up to 65,536 bytes |
| `desk.ask(kind,title,initial)` | Show an ALERT, CONFIRM, PROMPT, OPEN or SAVE dialog. Returns text or `nil` and a response code |
| `desk.changes(question)` | Save changes (1), discard (0) or cancel (-1) |
| `desk.text(x,y,w,h,body[,opts])` | Present up to 24,575 visible UTF-8 bytes. In `opts`, selection `[first,last)` uses zero-based byte offsets, `caret_x` and `caret_y` use cells, `scroll` and `total` use lines |
| `desk.open(path)`, `desk.launch(program,args)`, `desk.terminal(command)` | Request an action in response to a key or button press in the window |
| `pek.resource(name)`, `pek.profile(id,name,create)` | Resources and settings. See [pek](../../docs/SDK.md) |
| `json.decode(s)`, `json.isarray(t)` | [Decode JSON](lua/json.c) up to 256 KiB and 12,288 nodes. Arrays start at 1. Null is `json.null`. On malformed input returns `nil` and a description |

For a windowed program put `-- @window` on the first line. Use `-- @fullscreen` for a fullscreen program. Choose Run in Files, type the file name in a terminal or set it as the entry point in `package.app`.

For a `"key"` event, `desk.poll()` returns the event name, key code and two numbers for Ctrl and Shift. Compare each to 1 explicitly. Zero is truthy in Lua.

## Upstream sources

| Project | Version and changes | Original archive SHA-256 |
| --- | --- | --- |
| [XCC](https://github.com/tyfkda/xcc/tree/231c05bd02934058f3906039cee1100980abe19d) | Revision `231c05bd02934058f3906039cee1100980abe19d`, [MIT](cc/xcc/LICENSE). Includes modified parser, preprocessor and utility code | `60f2127b33f96145127d4e6df7b142532d5ffbc0d501092493a772f60de5cce9` |
| [Lua](https://www.lua.org/ftp/) | Lua 5.1.5, [license](https://github.com/PekaProject/D2/blob/main/core/lua/COPYRIGHT). Changes to I/O, libraries, error handling and numeric loops. The loader skips an initial UTF-8 BOM | `2640fc56a795f29d28ef15e13c34a47e223960b0240e8cb0a82d9b0738695333` |

The distribution includes both licenses. Checksums cover the original archives before local changes.
