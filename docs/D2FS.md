# D2FS

English · [Русский](ru/D2FS.md)

Each disk has one volume. PekOS and the image tool share the [same driver](../system/os/fs.c). The M1 reads and writes sectors.

## Working with images

`task volume` needs Python and Clang. It builds the tool on first use. These commands create a floppy, add two files and extract a copy of one of them.

```sh
task volume -- create build/data.img --medium floppy --add DOC/README.TXT=README.md
task volume -- mkdir build/data.img BIN
task volume -- put build/data.img --add BIN/TEST.D2=computer/tests/fixtures/boot.d2
task volume -- ls build/data.img
task volume -- capacity build/data.img
task volume -- space build/data.img
task volume -- get build/data.img DOC/README.TXT -o build/readme-copy.txt
task volume -- rm build/data.img BIN/TEST.D2
```

`create` replaces the image file. Choose a capacity with `--medium`.

| Medium | Capacity |
| --- | --- |
| `floppy` | 1,440 KiB |
| `data` | 16 MiB |
| `data32` or `hdd32` | 32 MiB |
| `hdd` | 128 MiB |

The file can omit trailing zero pages. To make a boot disk, pass `--add SYS/KERNEL.D2=build/kernel.d2 --boot SYS/KERNEL.D2` when creating it. Put the path inside the image before the equals sign and the host path after it. The tool creates missing directories and marks the protected boot file with an asterisk in listings.

## Format

Sectors are 512 bytes. Numbers are little-endian unsigned integers, 32 bits unless noted. The driver reads and writes D2FS 3. Rebuild older images from the original files.

| Sectors | Contents |
| --- | --- |
| 0 | Empty or a [D2B1 record](https://github.com/PekaProject/Peka-Computer/blob/main/docs/BIOS.md) pointing to a contiguous kernel file |
| 1-31 | Reserved |
| 32-63, 64-95 | Two 16 KiB indexes for even and odd generations |
| 96 onward | File data |

On a hard drive, the driver tries to align files of 16 KiB or more with a [storage page](https://github.com/PekaProject/Peka-Computer/blob/main/docs/HARDWARE.md#d2s1-storage). A 16 KiB write at that boundary touches one page. The gap before the file stays free. If alignment won't fit, allocation starts at the first free sector in the run.

The index header takes 128 bytes. The first five words are `D2FS`, version 3, capacity in sectors, generation and an Adler-32 checksum of the first 16 KiB of the index with the checksum field set to zero. Next come the number of extra pages (0-7), a bit mask selecting their active copies, seven page checksums and the bound kernel's sector, length and checksum. Unused fields are zero.

The first page holds 127 entries. Number 0 denotes the root. Each additional 128 entries requires two 32-sector page copies at the end of the disk. For page `i` counting from zero, the active copy starts at `capacity - 32 * (2 * (i + 1) - mask_bit[i])`. Data at the end of the volume can prevent growth. The volume holds up to 1,023 files and directories. A volume with up to 127 entries uses no extra pages until it first grows past that size.

| Entry bytes | Contents |
| --- | --- |
| 0-1 | Type. 0 free, 1 file, 2 directory |
| 2-3 | Flags. 4 write protection, 8 maintenance tool, 16 unmodified distribution file, 32 kernel data |
| 4-15 | Parent number, length in bytes, generation of the last entry change |
| 16-63 | Up to 47 UTF-8 bytes followed by a zero |
| 64-127 | Up to eight pairs of starting sector and sector count in logical order. Directories have no data |

Lookups ignore ASCII case and accept both path separators, `.` and `..`. A live entry's generation ranges from 1 to the current volume generation. Even a replacement of the same length changes it. Editors use it to detect another writer between open and save.

`dir`, `d2_drive.free_entries` and `task volume -- space` distinguish free entries from free sectors. The entry count accounts for both the format limit and the space at the end of the volume for growing the index. Future index pages and the copy made during a write also need free sectors. The driver returns `FS_CATALOG` when it runs out of entries. One batch accepts up to 511 objects.

The kernel combines `FS_PRIVATE` (32) with `FS_SYSTEM` (4) for files such as Wi-Fi profiles. Ordinary PekOS applications can't open or copy them. The disk image itself is unencrypted.

## Updating from a file

`D2_IMAGE` opens a volume inside a file on C or A. The installer holds the file open for reading from final verification through import. The descriptor owns the image index. The physical floppy stays in the drive.

Pass the descriptor in `fd` and the operation from [d2_os.h](../system/sdk/include/d2_os.h) in `flags`. A boot volume tool can use this call from the console or a linked shell window.

| Operation | `pos` | Data |
| --- | --- | --- |
| `D2_IMAGE_MOUNT` | Source volume sectors | Returns the index revision in four bytes |
| `D2_IMAGE_NEXT` | Previous entry number, initially 0 | Path relative to the image root. Same reply as `d2_next` |
| `D2_IMAGE_READ` | Byte offset | Path relative to the image root. Returns file contents up to the output buffer limit |
| `D2_IMAGE_APPLY` | HDD generation | `d2_batch` list with image revision. Can only update C |
| `D2_IMAGE_APP` | HDD generation | [AppInstall](../system/os/bundle.h) with HDD revision, directory name and publisher |
| `D2_IMAGE_SOURCES` | HDD revision | Source list. Pass the HDD generation in `fd` |

A [`.pek` package](APPS.md#offline-installation) has no boot record. The [packer](../system/os/pack.h) sizes the volume for its files and index pages, up to 128 MiB before compression. The image omits the unused tail. An update replaces distribution files in a single application directory. Another file occupying a required name causes `FS_EXISTS`. Dev copies examples to `C:/ex` only if that directory doesn't exist yet.

## Interrupted writes

When opening a volume, the driver selects the newest valid index. It checks sizes, checksums, tree links, unique names, cycles and overlapping extents. Only changed file sectors need replacement. The driver writes new data into free space, then writes the other copy of the index in one request. Old sectors stay allocated until that index is live. A heavily fragmented file may need a full rewrite and more free space.

During a batch import, `fs_begin` reserves the original extents and stages changes. `fs_commit` writes additional pages into their inactive copies and publishes one root. A system update binds that root to the new kernel. The root is valid only when it matches the D2B1 record in sector 0. Sector 0 is written last. Until then the old copy still works. Ordinary writes update only the affected extra page and one root.

Outside a batch, recovery covers one driver operation at a time, such as `fs_replace`, `fs_write` or `fs_copy`. D2FS keeps no file history. Formatting erases the volume, and separate operations commit independently. Removing media invalidates old descriptors. `task test:fs` runs the guest driver with a simulated disk and controlled failure points.

## Writing programs and floppies

The PekOS compiler creates a temporary file with exclusive access. Once the write succeeds, `D2_RENAME` with `D2_RENAME_REPLACE` publishes the result on the same volume. A new name needs only a rename. For an existing file, [fs_publish_file](../system/os/fs.c) transfers the size and extents from the temporary entry, releases it and commits the affected pages together. Directories, protected files and busy files can't be replaced. A failure before commit leaves the old result available and may leave a temporary file on disk.

[MKDISK](../system/dev/mkdisk.c) builds an image from a list of files with the guest D2FS driver. The default capacity is 2,880 sectors. `-s 16` selects 32,768 sectors. MKDISK streams chunks into a temporary file on the hard drive. The image can end after the last written sector. The header records the full capacity, so building a 16 MiB installation disk needs only a small buffer.

`format A: /image file.img` asks for confirmation, then passes `D2_WRITE_IMAGE` a read-only file descriptor on C and the generation of A. The kernel checks the caller's role and foreground status, the media capacity against the header, sector alignment, index and boot record. All live file extents and index pages must fit within the supplied image. Writes are refused if A is the boot drive, the media changed or files there are still open.

The kernel clears sector 0 before copying, writes it last and flushes the changes. An interrupted write may require reformatting. The previous contents are lost.
