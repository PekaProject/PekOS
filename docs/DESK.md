# PekOS desktop

English · [Русский](ru/DESK.md)

Press F10 for the PekOS menu, F6 to switch windows or Ctrl + W to close the current tab or window. If an action takes a while, Desk shows "Занято" (Busy) in the title bar. Press F3 on the desktop to check the task list.

## Display and mouse

For larger text, choose 640×400. To fit more windows, open **Settings > Display** and try 800×500 or 960×600. The maximum is 1024×640. The same panel controls pointer speed when PekOS handles mouse movement.

Double-click the title bar to maximize or restore a window. Resizable applications receive the new content dimensions. Desk scales fixed layouts proportionally.

Maximize Calculator, Guide or Player to see more calculations, chapters or tracks. Scroll a list by dragging the thumb or clicking the track. Rest the pointer over an icon to see its tooltip.

**Settings > Appearance** offers Peka, D2, FM and НГ. The default НГ (New Year) theme shows a lit tree in a snowy forest. To replace a custom image with the winter scene, select that theme, click Winter and apply.

## Files

If your computer supports Shared USB, insert a drive to share files with the host. Select the drive or open its properties to find the shared folder path.

Open Computer. The left and right arrows take you through the folders you've visited in this tab. Each tab has its own history. Use the up arrow or Backspace for the parent directory and the disk button for a list of drives.

Click **+** to open the current folder in a new tab. To open another folder, right-click it and choose **Open in new tab**. Each window holds up to six tabs. The close button in the window title bar closes all its tabs.

The star beside the path opens up to eight favorite folders. Use this menu to add the current folder or press Del to remove the selected favorite. **PekOS > Recent** stores paths to the last eight documents. Clearing the list leaves the files in place.

Select a file and press Space to preview text, BMP or PNG. Use ← and → to browse files and the mouse wheel to scroll text. The preview shows the first 8 KiB of text. Open PNG images over 524,288 pixels in the viewer.

Press Ctrl + L to enter a folder or file path such as `C:/autoexec.bat`. Right-click a file to copy its full path.

| Keys | Action in Files |
| --- | --- |
| Ctrl+click, Shift+click, Ctrl+A | Toggle one item, select a range, select all |
| Ctrl+T, Tab, Ctrl+W | Open a tab, switch to the next tab, close the current tab. Closing the last tab closes the window |
| Ctrl+Shift+T | Reopen the last closed tab with its navigation history |
| Space, Enter, Esc | Toggle preview, open the file in its application, leave preview |
| Ctrl+N, Ctrl+F, Esc | Open a second window here, search subdirectories, leave search. Try a partial name, `*.txt` or `a?.d2` |
| F2, F5, F7 | Edit the name at the icon, refresh, create a folder. Enter applies the name and Esc cancels |
| Ctrl+C, Ctrl+X, Ctrl+V | Copy, cut, paste. Copy across volumes, move within a volume |
| Ctrl+P, Ctrl+D, Ctrl+E | Properties, desktop shortcut, edit |
| Del, Ctrl+R | Move to Trash, restore from Trash |
| Ctrl+Z | Undo a single operation on a local disk until the next write to that disk |

Dragging moves files on the same drive and copies them across drives. Hold Ctrl to keep a copy in the original folder. If a name is taken, you can keep both files. Esc cancels the rest of the operation. Completed transfers stay in place.

Ctrl + Z restores the previous name or location, including after a move to Trash. It can also remove a newly created folder or a new copy. Replacements, directory merges, group operations and emptying Trash have no undo.

Drop text onto Notepad, an image onto Paint or Viewer, a movie onto Video, or several WAV files onto Player. An outline marks a window that accepts the selection. Drop a file onto Terminal to insert its path. To open a terminal in the current folder, right-click empty space and choose **Terminal here**.

Select a file in the Trash to see its original path at the bottom. Ctrl + R returns the file there if the name is free. Right-click the Trash icon and choose **Empty Trash** to delete everything in it. Files deleted from a floppy or with `del` bypass the Trash.

**Open with** can remember your choice for a file extension. PekOS stores your preferences in [associations.ini](../system/os/home/config/associations.ini).

Double-clicking a `.lua` file opens its source. To run it, right-click and choose **Run**. [Lua](DEVELOPMENT.md#running-lua-without-dev) comes with PekOS.

## Applications and tasks

**My apps** in [Applications](APPS.md) lists programs in `C:/apps` and `C:/games`. You can copy a `.d2` file straight into either directory. Choose **Desktop** to create a shortcut or **Tasks** for a list of running processes.

An application with resources gets a folder of its own. Here's an installed [Dev example](DEVELOPMENT.md#sharing-a-program).

```text
C:/apps/mayak/
    mayak.d2
    package.app
    icon.bmp
    resources/
```

The first line in `package.app` names the executable. The title and icon are optional. Save the file in UTF-8.

```ini
entry=mayak.d2
title=Beacon
icon=icon.bmp
```

Double-click the folder to start `mayak.d2` or choose **Show contents** to look inside. Copy the whole folder to transfer the application. In the terminal it's an ordinary directory.

You can let Files write `package.app` for you. Give the executable the same base name as the folder, select it and press Ctrl + P. Enter a title and select a BMP icon. Choose **Apply** or **Shortcut**.

### Included applications

In the Open dialog, click the extension list or press Ctrl + F to show all files. Folders stay visible. If the application does not specify a file, Desk looks in Recent for its last available folder.

**Notepad** opens UTF-8 text up to 32 KiB. F2 or Ctrl + S saves the file. F4 lets you change its name. Double-click to select a word. Hold Shift to select with the arrow keys or Ctrl to move by word. Ctrl + F searches for the selection, F3 repeats the search, Ctrl + R opens Replace and Ctrl + G jumps to a line.

Ctrl + T or Ctrl + N creates a tab. Ctrl + O opens a file and Ctrl + Tab switches documents. One window holds up to six tabs with separate selections, scroll positions and undo histories. Closing the window prompts for each modified document.

**Code** comes with [Peka Dev](DEVELOPMENT.md#a-project-with-several-files). Use it to edit and build C, [D2IR assembly](DEVELOPMENT.md#d2ir-assembler) and Lua projects. In Files, select a `.d2` program and press Ctrl + E to [inspect its instructions](DEVELOPMENT.md#d2ir-disassembler). Double-click to run it.

**Viewer** reads uncompressed 8-, 24- and 32-bit BMPs and non-interlaced PNGs. PNGs can be up to 4096 pixels per side and 4,194,304 pixels in total. Transparent areas appear white. Use Left and Right for adjacent images in the folder. The wheel changes the zoom. Press 1 for actual size, 0 to fit or Ctrl + E to edit.

**Paint** saves BMPs. When opening a PNG or an oversized image, it offers to save a separate copy. The canvas holds up to 24,576 pixels, with a limit of 192 per side. Keys 1 through 8 select the brush, eraser, fill, line, rectangle, selection, oval and eyedropper. Use the Canvas menu to crop to a selection, resize, flip or rotate. Ctrl + Z undoes and Ctrl + Y redoes.

[Player](../system/desk/apps/player.c) plays 8- and 16-bit PCM WAV files, mono or stereo, from 4 to 48 kHz. Ctrl + O adds a recording. Del or the cross removes it from the queue and leaves the file on disk. Drag the slider or press Left or Right to seek in five-second steps. Space pauses playback and releases the sound card.

S shuffles the queue while the current track keeps playing. R toggles repeat. Ctrl + S saves up to 32 entries in M3U format and Ctrl + L loads a playlist. Relative paths start in the playlist folder. Save the list beside your WAV files to move them together.

[Video](../system/desk/apps/video.c) opens MPG and MPEG files containing an MPEG-1 program stream at 320×200 and 25 fps. Optional MP2 audio can be mono or stereo at 32, 44.1 or 48 kHz. Remove Video in Programs. A regular update preserves that choice.

Ctrl + O opens a file. Space pauses playback. Left and Right seek five seconds. Up and Down adjust volume and M toggles mute. Press F or double-click the picture for fullscreen playback. Move the pointer to see the controls. Esc returns to the window.

<details>
<summary>Convert a video with FFmpeg</summary>

```sh
ffmpeg -i input.mp4 -vf "fps=25,scale=320:200:force_original_aspect_ratio=decrease,pad=320:200:(ow-iw)/2:(oh-ih)/2,setsar=1" -c:v mpeg1video -q:v 5 -g 12 -bf 0 -c:a mp2 -ar 32000 -ac 2 -b:a 128k -f mpeg movie.mpg
```

</details>

**Calculator** accepts a decimal point or comma. Ctrl + C copies the result and Ctrl + V pastes a number. In **Clock**, Enter starts or stops the stopwatch, Ctrl + C copies its reading and Del resets it.

### Guide and Demo

To open help for the active window, assign a shortcut to `help` in [keys.ini](../system/os/home/config/keys.ini). F1 opens a terminal by default. In Guide, press Ctrl + F to search articles. In Demo, press F4 to read the source or Ctrl + S to save your own copy. Try the [Lua palette](../system/os/apps/demo/src/palette.lua) to pick a color and copy its `desk.rect` index or RGB value.

Guide reads the [built-in chapters](../system/os/apps/guide/book.txt). A host can supply additional chapters through the M1 `manual` field. These chapters can only link to articles. Demo selects examples based on devices and network access.

The synthesizer needs a D2 Sound FM card. Use the oscilloscope to see [microphone input](https://github.com/PekaProject/Peka-Computer/blob/main/docs/DEVICES.md#pcm-input) or the GitHub client to explore a project's history if the GitHub API is reachable.

## Color and Unicode

The terminal supports the same [commands](OS.md#terminal) as the console. If you have access to `wttr.in`, try a forecast in color.

```text
net get https://wttr.in/London?lang=en
```

If the table wraps, widen the window. The terminal reflows existing output without another request.

The PekOS font covers Latin, Cyrillic and digits. For other characters the system requests [glyph masks from the M1](https://github.com/PekaProject/Peka-Computer/blob/main/docs/GRAPHICS.md#text-and-font-rom). A wide character takes two cells. A combining mark overlays the previous character. The terminal preserves one such mark. Complex right-to-left layout and joined emoji sequences aren't supported yet. A missing glyph appears as `�` at the original character's width.

The terminal supports ANSI foreground and background colors, 256-color and RGB escapes, bold, italic, dim, underline and strikethrough. In graphics mode the whole screen shares one palette. Rare colors are approximated when it fills up. The text console keeps exact RGB values.

## Workspace

You can edit settings directly in `C:/home/config`. To open Files on the left with a terminal on the right, uncomment three lines in [windows.ini](../system/os/home/config/windows.ini).

```ini
files=left
terminal=right
open.files=@terminal
```

Close Files, press F5 on an empty part of the desktop and open Files again. Other positions include `center`, `max`, `hide` and pixel coordinates such as `calc.d2=20 40`. The `open.` and `close.` rules can open a built-in window or a windowed D2 application at an absolute path on C. Windows created by a rule don't trigger further actions. You can define up to 32 rules.

The four entries from `first` to `fourth` in [startup.ini](../system/os/home/config/startup.ini) set the order in which programs open at login. Assign shortcuts in [keys.ini](../system/os/home/config/keys.ini) and replace the clock and help actions in [panel.ini](../system/os/home/config/panel.ini). After editing, press F5 on an empty part of the desktop.

Shortcuts live in `C:/home/desktop`. A `.lnk` file holds a path and an optional label on line two. Relative paths start at the shortcut's folder. For built-in windows use `@files`, `@terminal`, `@settings`, `@programs`, `@tasks` and `@trash`. To edit a shortcut, select it in Files and press Ctrl + E.

Choose a theme and wallpaper in [desktop.ini](../system/os/home/config/desktop.ini). Override specific colors in [palette.ini](../system/os/home/themes/palette.ini). For example, `accent=#7dd7ca` changes the active title bar.

## Your own window

The [counter](../system/examples/desk/counter.c) uses only SDK headers and PekOS calls. Click "+1" or press Space to increment it. Reset clears the count. To build a disk with the program, run these commands from the repository root.

```sh
task cc -- system/examples/desk/counter.c --ram 65536 --stack 32768 -o build/my-counter.d2
task app:info -- build/my-counter.d2 --title "Counter" --kind window --icon program
task volume -- create build/counter.img --medium data --add APPS/COUNTER.D2=build/my-counter.d2
```

Copy `A:/APPS/COUNTER.D2` into `C:/APPS` or launch it from the disk. `app:info` writes a [D2AP descriptor](../system/sdk/include/d2_app.h) in the reserved area on the first page of a d2cc program. Repeat this step after rebuilding. Launch modes are `window`, `console`, `fullscreen` and `tool`. Programs without a descriptor take control directly. A window client requires `window`.

### Window protocol

[desk.h](../system/sdk/include/desk.h) defines version 4. `desk_begin` sets a title of up to 79 UTF-8 bytes and the content dimensions. A window's minimum size must fit on a 640×400 desktop, with 160×48 to 628×338 pixels of content. `desk_resize` sets a lower bound and enables resize events.

- `desk_label`, `desk_button`, `desk_rect` and `desk_control` add up to 56 items. Choose from labels, monospace text, buttons, fields, checkboxes, menus, progress indicators and rectangles. `DESK_CAPTION` draws a heading. An item's label holds up to 119 UTF-8 bytes.
- In `desk_add`, set the height of `DESK_LABEL`, `DESK_MONO` and `DESK_CAPTION` to 16 or 32 pixels. `DESK_BUTTON` accepts heights of 21 pixels or more. At 48 pixels or taller, a button uses large text if it fits.
- `desk_show` sends the used part of the form. `desk_present` adds up to 24,576 bytes of `DESK_TEXT`, `DESK_CODE` with syntax colors or `DESK_BITMAP`. `desk_bitmap` sends palette indices in chunks for images up to 65,536 pixels. `DESK_ILLUSTRATION` hides the crosshair. The receiver changes frames after the final chunk.
- The `DESK_FULLSCREEN` bit in `DESK_FOCUS.x` indicates fullscreen support. After a key or click in the active window, send a 320×200 view with a 320×200 `DESK_BITMAP` and the `DESK_FULLSCREEN` flag. Desk reports pointer coordinates in `DESK_MOVE`. Clear the flag to return to the window. Esc restores the window immediately. Clear the flag when handling that key as well.
- `desk_poll` returns 1 for an event, 0 for an empty queue or a negative error. Call `d2_sleep_ms` while idle. One message holds up to 16 events, including keys, clicks, double clicks, scroll, drag, release, focus, resize and close requests.
- For `DESK_KEY`, `value` holds the key code. Fields `x` and `y` report Ctrl and Shift. Compare each to 1. In Lua, `desk.poll()` returns the same values after `"key"`.
- With `DESK_TABS`, the close shortcut sends `DESK_KEY` with value 23. The title bar close button closes the whole window. Combine this flag with `DESK_ON_CLOSE` to check all tabs.
- For `DESK_WHEEL`, `value` holds the wheel delta and `x` and `y` give the pointer position in view coordinates. Use them to pick which list to scroll.
- `desk_hint(v,x,y,w,h,text)` defines a tooltip. A `DESK_ICON` uses its `text` field instead. For lists, use `desk_track`, `desk_scrollbar` and `desk_scrolling` with `DESK_TRACK`. See [Guide](../system/desk/apps/guide.c).
- `desk_accept(v,"BMP PNG",1)` allows a single image to be dropped. Set a limit up to 32 for groups. Each `DESK_DROP` carries a one-based index in `value`, batch size in `x` and media generation in `y`. Copy `desk_drop_path()` before polling again. Each hint or extension list takes one view item.
- `desk_choose(title,initial,"BMP PNG",out)` opens a filtered picker. After a successful open or save, pass the full path to `desk_document(path)`. Lua offers `desk.hint`, `desk.accept("BMP PNG",1)`, `desk.ask(desk.OPEN,title,initial,"BMP PNG")` and `desk.document`. For `"drop"`, `desk.poll()` returns the path as its fifth value.
- The filter `"C H =Makefile"` accepts C sources, headers and the file named Makefile. Call `desk_choose(title,path,"/",out)` to pick a folder. Confirm with the field empty to select the current folder.
- If event polling and dialogs live in separate C files, put `#define DESK_SHARED_INPUT input_queue` before including `desk.h` in each file. Define `desk_input input_queue;` in one file to share the input queue across the window.
- `DESK_ON_CLOSE` lets the client decide when to close. `DESK_DIRTY` marks an unsaved document. `desk_ask` displays an alert, confirmation, text prompt, open or save dialog. `desk_changes` asks what to do with unsaved changes. [Notepad](../system/desk/apps/notepad.c) and [Paint](../system/desk/apps/paint.c) use the same calls.
- The [window manager](../system/desk/client.c) validates sizes and bounds and keeps the last view until it changes. Static windows need no timer redraws. A client can access files and the [kernel channel](OS.md#process-communication). The desktop owns input and display. For playback, acquire the sound card with `d2_audio_acquire()` and return it with `d2_audio_release()`.
- In response to a user action in the active window, `desk_open(path)` opens a file, `desk_launch(path,args)` starts a program and `desk_terminal(command)` fills in a terminal command. The user reviews it and presses Enter. One action allows one request.
