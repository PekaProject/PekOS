"""Test a clean installation or an upgrade from a previous installer archive."""

from pathlib import Path
import re
import tempfile
import zipfile

import checks
from appinfo import DESCRIPTOR, OFFSET
from volume import CAPACITY, volume
from paths import BUILD
import system


def previous(archive, folder):
    disk = Path(folder) / "previous.img"
    try:
        with zipfile.ZipFile(archive) as version:
            previous = version.getinfo("hdd.img")
            if (
                not 512 <= previous.file_size <= CAPACITY["hdd"] * 512
                or previous.file_size % 512
            ):
                raise SystemExit("Неверный размер HDD в ZIP")
            disk.write_bytes(version.read(previous))
    except KeyError:
        raise SystemExit(
            "Для обновления нужен архив PekOS с установленной системой в hdd.img"
        ) from None
    except zipfile.BadZipFile:
        raise SystemExit("Не удалось прочитать HDD из ZIP") from None
    if volume(disk, action="capacity") != CAPACITY["hdd"]:
        raise SystemExit("Нужен образ HD128 из архива PekOS")
    init = Path(folder) / "init.d2"
    volume(disk, action="get", name="sys/init.d2", output=init)
    data = init.read_bytes()
    if len(data) < OFFSET + DESCRIPTOR.size:
        raise SystemExit("Повреждён файл sys/init.d2 в HDD из ZIP")
    title = (
        DESCRIPTOR.unpack_from(data, OFFSET)[-1]
        .rstrip(b"\0")
        .decode(errors="replace")
    )
    old = re.fullmatch(r"PekOS ([0-9]+\.[0-9]+\.[0-9]+)", title)
    if not old or tuple(map(int, old[1].split("."))) >= tuple(
        map(int, system.version().split("."))
    ):
        raise SystemExit("Нужен HDD с предыдущей версией PekOS")
    print(f"{title} -> PekOS {system.version()}", flush=True)
    document = Path(folder) / "user.txt"
    document.write_text("До обновления", encoding="utf-8")
    config = Path(folder) / "panel.ini"
    config.write_text("pin1=C:/apps/guide\n", encoding="utf-8")
    volume(
        disk,
        files=[
            ("games/user.txt", document),
            ("home/config/panel.ini", config),
        ],
    )
    return disk


def main():
    parser = checks.arguments()
    parser.add_argument("--upgrade-from", type=Path)
    parser.add_argument("--section", choices=(
        "core", "files", "workspace", "apps", "audio", "guide", "demo", "graphics", "web", "profile"
    ))
    args = parser.parse_args()
    args.settings = {"PEK_VERSION": system.version()}
    if args.section:
        if "desk" not in args.suites.split(","):
            parser.error("--section требует --suites desk")
        args.settings["D2_DESKTOP_SECTION"] = args.section
    if not args.upgrade_from:
        checks.tests(args)
        return
    with tempfile.TemporaryDirectory(dir=BUILD) as folder:
        disk = previous(args.upgrade_from, folder)
        args.settings["D2_UPGRADE_HDD"] = str(disk)
        checks.tests(args)


if __name__ == "__main__":
    main()
