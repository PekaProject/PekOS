# Applications

English · [Русский](ru/APPS.md)

Open **Applications > Catalog** and choose **Refresh**. Search by part of a name, author or ID. Select a row and click **Install**. The program will appear in **My apps**.

In **My apps**, start typing a name or file name and press Enter. Tab switches sections. Home and End take you to the top and bottom of the catalog, updates and sources lists.

In **Updates**, choose **Check**. Close the program you're replacing. You can update it on its own or select all available updates. To update PekOS itself, open [About](OS.md#updating-an-existing-installation).

## Adding a source

In **Sources**, click **Add** or press Ctrl + N. Paste a catalog URL or a link to a single program's `index.bin`. Check the key fingerprint with the author before confirming. The catalog combines entries from all enabled sources.

**Remove** disconnects the source and leaves installed applications on disk. To uninstall an application, select it in **My apps** and click **Delete**. You can restore it from the Trash.

PekOS caches the lists on the hard drive. Opening the window makes no network requests. Your host may ask for permission when you download from a new site.

## Offline installation

Open a `.pek` file in Files or choose **From disk** in Applications (Ctrl + O). Review the contents before installing. Local packages are unsigned. Use files from authors you trust.

Starting with PekOS 1.6, `mkdisk --app` and `task app:pack` compress [D2FS](D2FS.md) images in 32 KiB LZ4 blocks. The installer reads each block on demand and checks its checksum. It also reads uncompressed packages.

A package can hold up to 128 MiB **before compression**, including D2FS metadata. For online installation, the hard drive needs space for the download and the extracted files. For installation from a floppy or Shared USB, PekOS reads directly from the removable volume.

Since PekOS 1.5 you can share a Lua application as source. Put `main.lua`, its modules and a plain text `package.app` in one folder.

```ini
entry=main.lua
title=Counter
```

The [Lua example](../system/examples/dev/counter.lua) opens a window. Keep `-- @window` on the first line. For online distribution, add `requires=pekos>=1.6.0`. The interpreter comes with PekOS.

A single `.d2` file runs straight from a floppy. For an application with resources, [copy its folder](DEVELOPMENT.md#sharing-a-program) to `C:/apps`. To transfer everything in one file, run this on a computer with Dev.

```bat
mkdisk --app mayak -o A:/mayak.pek
```

On the second computer you only need PekOS. You can also install from a terminal.

```bat
install A:/mayak.pek
```

## Packaging your own program

Try the [counter](../system/examples/desk/counter.c). Its [package.app](../system/examples/publish/counter/package.app) lives in the application folder. For offline use, only the first line, `entry=counter.d2`, is required.

For online distribution, set the author, title, version, minimum PekOS version and update URL. Choose a stable ID such as `studio.counter`. Use lowercase ASCII letters, digits, hyphens, dots and underscores. The system reserves the `peka.` prefix. Keep preferences outside the installation folder with [pek_profile](../system/sdk/include/pek_app.h).

Build the package from the repository root with [d2cc](https://github.com/PekaProject/D2/blob/main/docs/D2CC.md#building-the-compiler).

```sh
task cc -- system/examples/desk/counter.c --ram 65536 --stack 32768 -o system/examples/publish/counter/counter.d2
task app:info -- system/examples/publish/counter/counter.d2 --title Counter --icon calc
task app:pack -- system/examples/publish/counter -o system/examples/publish/counter.pek
```

For online updates, generate an Ed25519 key once with OpenSSL 3. Use a new file outside the repository and keep a backup. Keep the private key on the signing machine.

```sh
openssl genpkey -algorithm ED25519 -out ../studio.pem
```

### A single program on GitHub Releases

Set `update=https://github.com/OWNER/REPO/releases/latest/download` in `package.app` for the [latest GitHub release](https://docs.github.com/en/repositories/releasing-projects-on-github/linking-to-releases). Replace OWNER and REPO, rebuild the package and run

```sh
task app:publish -- system/examples/publish/counter.pek --key ../studio.pem -o build/single
```

Attach `index.bin` and every `app-*.part` file in the output directory to the same regular release. Share `https://github.com/OWNER/REPO/releases/latest/download/index.bin` and the fingerprint printed by the command. For the next release, bump `version`, rebuild and sign with the same key into an empty directory.

### A catalog of programs

Set the catalog name and URL in [catalog.json](../system/examples/publish/catalog.json). Add one entry to `apps` per program. Resolve `file` relative to the JSON file. The application's `update` URL joins the catalog URL and `channel`, for example `https://example.org/programs/counter`.

```sh
task app:publish -- system/examples/publish/catalog.json --key ../studio.pem -o build/site
```

Upload the contents of `build/site` to the catalog URL, keeping the directory structure. Share that one URL. A catalog holds up to 48 entries and 16 KiB of metadata.

### Listing a source

Open a pull request for [distribution/sources.json](../distribution/sources.json). Add an object with `name`, `url` and `key`. Use the 64 hexadecimal digits of the public key printed by `app:publish`. For a single program, also set `app` to its `id`. Leave `/catalog.bin` or `/index.bin` off the URL.

Once the list is published, users can refresh the catalog to see your programs. You can publish later versions yourself at the same address with the same key. To share directly, just send the link.

## Terminal commands

| Command | Action |
| --- | --- |
| `update --catalog` | Refresh the lists |
| `update --cache` | Show cached entries offline |
| `update --sources` | List sources |
| `update --add URL`, `update --remove URL` | Connect or disconnect a source |
| `install studio.counter` | Install by ID |
| `install URL` | Add a single release and offer to install it |
| `update --apps` | Check for updates |
| `update studio.counter`, `update --all` | Update one application or all of them in turn |
