<h1 align="center">PekOS</h1>

<p align="center">English · <a href="README.ru.md">Русский</a></p>

PekOS is an operating system for the [M1](https://github.com/PekaProject/Peka-Computer). Boot from a floppy, open a terminal and write your first Lua program. With Dev you can compile C, assemble D2IR and rebuild PekOS from within the system.

[Download disk images](https://pekaproject.github.io/PekOS/pekos/PekOS.zip) · [User guide](docs/OS.md) · [Dev](docs/DEVELOPMENT.md) · [SDK](docs/SDK.md)

![PekOS desktop](docs/coast.png)

## First boot

Use `install.img` to install PekOS on an empty drive. Eject the floppy and restart. To skip installation, boot `hdd.img` in [Standalone](https://github.com/PekaProject/Peka-Standalone).

On an existing system, open **About** to check for updates. If it still uses the old update channel, insert the new floppy, run `update A:` and [restart without the floppy](docs/OS.md#updating-from-a-floppy).

## Building from source

```sh
task build
```

You'll need Git, Python 3.10+, [Task](https://taskfile.dev/) and the [D2 toolchain](https://github.com/PekaProject/D2/blob/main/docs/D2CC.md). Task checks out the versions of D2 and Peka Computer in [peka.lock](peka.lock) and builds `build/os-boot.img` and `build/pekos-hdd.img`.

[Desktop applications](docs/DESK.md) · [Packaging](docs/APPS.md) · [Releases](docs/RELEASES.md) · [License](LICENSE) · [Artwork and sound](docs/ASSETS.md)
