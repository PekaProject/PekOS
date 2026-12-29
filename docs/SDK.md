# PekOS application SDK

English · [Русский](ru/SDK.md)

Try the counter in [C](../system/examples/desk/counter.c) or [Lua](../system/examples/dev/counter.lua). The desktop draws the same window for both programs. PekOS runs Lua source out of the box. Install [Dev](DEVELOPMENT.md) to compile on the virtual machine.

## Resources and settings

Find resources next to the executable. Keep preferences separate so the user can move the application or replace it during an update.

```lua
local pek = require("pek")
local icon = assert(pek.resource("icon.bmp"))
local path = assert(pek.profile("mayak", "prefs.txt", true))
local data, serial = pek.read(path)
if not data and serial == -2 then
    assert(pek.save(path, "color=teal\n"))
elseif not data then
    print("Read error", serial)
else
    print(data)
end
```

`pek.resource` resolves paths relative to `arg[0]`. That points to the `.lua` source or the compiled `.d2` file. For `require("part")` the interpreter checks `part.lua` and `part/init.lua` alongside the program. Copy them with the application. Ordinary relative file names start at the working directory.

In C, include [pek_app.h](../system/sdk/include/pek_app.h) and [pek_file.h](../system/sdk/include/pek_file.h). Use `char path[256]` for paths. Paths can't contain zero bytes. Data can contain any byte.

| Lua | C | Lua result |
| --- | --- | --- |
| `pek.cwd()`, `pek.path(name)` | `d2_getcwd`, `pek_path` | Working directory, absolute path with `/` separators |
| `pek.resource(name)` | `pek_resource` | Path to an application resource |
| `pek.profile(id,name,create)` | `pek_profile` | `C:/home/config/id/name`. Pass `true` to create directories |
| `pek.mkdir(path)`, `pek.stat(path)` | `mkdir`, `stat` | 0 on creation, or type `"file"` or `"dir"` and size on lookup |
| `pek.next(path,cursor)` | `d2_next` | Next cursor, name, type and size. Start with 0. No results at the end |
| `pek.drive("S")` | `d2_disk_info` | Table with `generation`, `mounted`, `writable`, `shared`, `boot`, `sectors`, `free_bytes`, `free_entries` and `revision` |
| `pek.read(path)` | `pek_read(path,&serial,buf)` | Contents and media generation. The C function returns the length |
| `pek.save(path,bytes)` | `pek_save(path,bytes,n,NULL,0,0)` | 0 on create or replace |

On error, `pek` functions return `nil` and a negative code. In C, SDK functions return the code directly, while `stat` and `mkdir` set `errno`. Invalid types and zero bytes in a name raise Lua errors.

## Saving an edit

```lua
local original, serial = pek.read(path)
if not original then return nil, serial end
local changed = original:gsub("color=teal", "color=mint")
local ok, err = pek.save(path, changed, original, serial)
if not ok then
    print("Changes still in memory", err)
end
```

In C, call `pek_save(path,changed,n,original,length,serial)` with the entire original document. The check returns `-116` if the file changed or disappeared, or the disk was replaced. A busy file may return `-16`. Offer to save under a different name. Compare the next edit with the last saved version.

A document can be up to `pek.LIMIT` or `D2_CALL_MAX`, 32 KiB. In C, allocate that many bytes for `pek_read` even for a short file. It doesn't append a zero. For larger files, read in chunks with `io.open` or `fopen`. On a shared drive, check for media and handle errors from the operation itself.

## Process communication

In C, include [d2_os.h](../system/sdk/include/d2_os.h). For two-way communication, start a helper with `pek.link`. The parent addresses the helper by its process ID. The helper uses 0 for its parent.

| Lua | C | Lua result |
| --- | --- | --- |
| `pek.exec(path,args,background)` | `d2_exec` | Exit status or background PID if `true` |
| `pek.link(path,args)` | `d2_start_linked` | PID of the linked child |
| `pek.job(pid)` | `d2_job_info` | Fields `name`, `pid`, `instance`, `ram`, `steps`, `steps_hi`, `polls`, `background` and `waiting` |
| `pek.post(pid,bytes)` | `d2_post` | 0 on send. The channel stays busy until the receiver reads the message |
| `pek.receive(pid)` | `d2_receive` | Byte string. No return values if no message has arrived |
| `pek.clip_set(bytes)`, `pek.clip_get()` | `d2_clip_set`, `d2_clip_get` | Bytes written, clipboard contents |

Messages range from 1 byte to 32 KiB. The parent and its linked windows share the clipboard. An empty string clears it. While awaiting a reply, handle window events or yield with `d2.sleep(10)`.

## Networking

In C, include [d2_net.h](../system/sdk/include/d2_net.h). In Lua, use `local net = require("net")`. Dev includes examples of [Wi-Fi selection](../system/examples/dev/wifi.lua), [HTTP](../system/examples/dev/web.lua) and an [echo server](../system/examples/dev/echo.lua). Check the [network adapter](https://github.com/PekaProject/Peka-Computer/blob/main/docs/ABI.md#network-adapter) flags first. External access depends on the host.

| Purpose | C | Lua |
| --- | --- | --- |
| Adapter and peers | `d2_net_config`, `d2_net_peer`, `d2_net_lookup` | `config()`, `peers()`, `lookup(name)` |
| Wi-Fi | `d2_wifi_scan`, `d2_wifi_join`, `d2_wifi_leave`, `d2_wifi_saved`, `d2_wifi_forget` | `wifi()`, `join(ssid [, password])`, `leave()`, `saved()`, `forget(ssid)` |
| LAN stream | `d2_net_listen`, `d2_net_connect`, `d2_net_accept` | `listen(port)`, `connect(host, port)`, `accept(fd)` |
| LAN datagrams | `d2_net_udp`, `d2_net_sendto`, `d2_net_recvfrom` | `udp([port])`, `sendto(fd, host, port, bytes)`, `recvfrom(fd)` |
| Reading and writing | `d2_net_read`, `d2_net_write` | `read(fd [, limit])`, `write(fd, bytes)` |
| Events and close | `d2_net_wait`, `d2_net_address`, `d2_net_close` | `wait(fd, events [, ms])`, `address(fd)`, `close(fd)` |
| External client | `d2_tcp_connect`, `d2_udp_connect` | `tcp_connect(host, port)`, `udp_connect(host, port)` |
| External server | `d2_tcp_open`, `d2_udp_open` | `tcp_open(port)`, `udp_open(port)` |
| HTTP(S) | `d2_http_open`, `d2_http_status`, `d2_http_headers` | `http(method, url [, body, headers, ms])`, `status(fd)`, `headers(fd)` |

The process sends `D2_NETWORK` through port 33. Set `flags` to the `D2N_*` operation, `fd` to the descriptor and `pos` to the operation parameter. On port 37 the kernel supplies the socket owner's PID.

### Wi-Fi

The [driver](../system/os/wifi.c) stores up to eight profiles on the boot disk and reconnects after sleep. Profile operations are `D2N_WIFI_JOIN`, `D2N_WIFI_FORGET` and `D2N_WIFI_SAVED`. The kernel adds the `D2_WIFI_SAVED` bit (8).

`wifi()` lists networks with `ssid`, `locked`, `saved` and `active`. `saved()` lists saved names in selection order. Neither includes passwords. Bit 64 (`D2_NET_WIFI`) on the adapter indicates active Wi-Fi.

For a network picker, save `d2_wifi_revision()` before calling `d2_wifi_scan`. Pass it to `d2_wifi_join_at(ssid,password,revision)` or `d2_wifi_leave_at(revision)`. On `-116` the list changed during selection. Refresh it and ask again. To join a known network directly, use `d2_wifi_join` with its implicit revision of zero.

### Sockets

C returns negative errors. Lua returns `nil, code`. An address consists of `host, port`. `recvfrom` returns `bytes, host, port`. In C, `d2_datagram` carries the data and address. Bind UDP to port 0 for automatic assignment. `255.255.255.255` broadcasts on the current LAN. A TCP server calls `accept` when readable. Use `write` and `read` for a connected external UDP client, `recvfrom` and `sendto` for a server.

1. An external call may return a descriptor before permission arrives. Check `ASK`, then wait for `READY`. For HTTP, inspect status and headers, then use `read` for the body. Pass headers in a single string separated by `\n`. C's `d2_http_open` takes method, URL, headers, body, body size and timeout in that order.
2. `wait` returns the requested events that are ready. `IN=1` means data, EOF or a new client. `OUT=2` means space to write, `READY=4` a connection or completed request and `ASK=8` a pending permission. Prefix the names with `D2_NET_` in C. A zero timeout polls immediately. A positive timeout of up to 60,000 ms sleeps the process. A zero result means timeout.
3. Streams may read or write only some of the data. Retry the rest. An empty string from a stream means EOF. On `-11`, wait for the required direction. UDP preserves message boundaries. A datagram larger than the receive buffer is discarded with `-90`.
4. Close each descriptor when done. The OS releases sockets on process exit. A stale descriptor after restore returns `-9`. Open a new connection.

## USB

Include [pek_usb.h](../system/sdk/include/pek_usb.h) or load the [usb module](../system/dev/lua/usb.c). Pass the device protocol name. Port 0 selects the first matching socket. Reopen after replacement. A handle remembers the original connection generation.

| Lua | C | Result |
| --- | --- | --- |
| `usb.open(protocol,port)` | `pek_usb_find(protocol,port,&device)` | An object with `protocol`, `port` and `version` in Lua. Fills a `d2_device` in C |
| `device:call(op,bytes)` | `pek_usb_call(&device,op,buf,n,cap)` | Up to 4096 bytes. In C, the reply replaces the request in the same buffer and the call returns the length |
| `device:poll()` | `pek_usb_call(&device,D2_USB_EVENT,buf,0,cap)` | Next device event, `-11` if empty |
| `usb.change()` | `pek_usb_next(&event)` | Device change. In Lua, the port and `"add"`, `"shared"` or `"remove"` |

For text protocols, `device:query(command,...)` calls operation 1. Tabs separate fields. Empty fields and zero bytes are invalid. Lua returns up to 32 values, converting numeric fields to numbers. An empty reply gives `true`.

## Other services

- [Windows, events and dialogs](DESK.md#window-protocol), [Lua calls](../system/dev/README.md#guest-lua-sdk) and [palette and clipboard](../system/os/apps/demo/src/palette.lua)
- [d2_os.h](../system/sdk/include/d2_os.h) provides `d2_command_key()` for shortcuts and `d2_yes()` for confirmation on Russian and English keyboard layouts. Keep the original character when entering text.
- For [microphone input](https://github.com/PekaProject/Peka-Computer/blob/main/docs/DEVICES.md#pcm-input), check `D2_AUDIO_INPUT`. In a window, call `d2_audio_acquire()` before capture and `d2_audio_release()` on exit, including errors. See the [oscilloscope](../system/os/apps/demo/src/scope.c).
- [JSON in C](../system/sdk/include/pek_json.h) and a [GitHub client in Lua](../system/os/apps/demo/src/github.lua)
