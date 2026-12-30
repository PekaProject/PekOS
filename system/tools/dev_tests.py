"""Test Peka Dev. The compiler and system builds run separately."""

import hashlib
from pathlib import Path
import tempfile
import system

from paths import ROOT, BUILD
from volume import volume

OUT = BUILD / "dev"
INSTALL = "@insert:tools.img\n@setup\n@insert:source.img\n@setup\n@eject"
SYSTEM = "../os-boot.img"


def get(image, name, target):
    volume(OUT / image, action="get", name=name, output=target)
    return target.read_bytes()


def self_build(guest):
    """The second generation builds and links the third, including a fresh LIBC.A."""
    guest(
        "blank",
        f"""{INSTALL}
cd src
make -f cc.mk
@save cc-first.img
@ok
?Собрано целей
out/cc.d2 ../ex/hello.c -o out/hello.d2
@ok
out/hello.d2
?Привет из PekOS!
""",
        SYSTEM,
        log="self-first.log",
    )
    guest(
        "cc-first.img",
        """cd src
copy out/cc.d2 out/mid.d2
@ok
make -B -f cc.mk CC=out/mid.d2
@save cc-next.img
@ok
?Собрано целей
out/cc.d2 ../ex/hello.c -o out/test.d2
@ok
out/test.d2
?Привет из PekOS!
""",
        log="self-next.log",
    )
    for name in ("cc.d2", "libc.a"):
        first = get("cc-first.img", "SRC/OUT/" + name, OUT / ("first-" + name))
        again = get("cc-next.img", "SRC/OUT/" + name, OUT / ("next-" + name))
        if first != again or (name == "libc.a" and first != (OUT / name).read_bytes()):
            raise SystemExit(f"После пересборки изменился {name}")
        print(
            f"{name} совпадает побайтно, {len(first)} байт, SHA-256 {hashlib.sha256(first).hexdigest()}"
        )
    for path in ("cc-first.img", "cc-next.img"):
        (OUT / path).unlink()


def screenshot(*names):
    from screen import write_png

    for name in names:
        rgba = OUT / (name + ".rgba")
        write_png(OUT / (name + ".png"), rgba.read_bytes(), 640, 400)
        rgba.unlink()


def sessions():
    return """cc ex/menu.c -o ex/menu.d2
@ok
@session
cd ex/boot
make
?boot.img
@blank
@write boot.img
@bare"""


def assembly_cases(temp):
    files = []
    commands = ["asm a:/hello.asm -o greet.d2 --symbols", "@ok"]
    cases = (
        ("badreg", "add r1, r1, r3", "Регистр r3 не объявлен"),
        ("badtype", "itod r2, r1", "Нужен регистр типа d"),
        ("badjmp", "jmp nowhere", "Нет метки nowhere"),
        ("missing", "call r1, unknown, r1", "Нет определения unknown"),
        ("port", "sys r1, 65536, r2", "Номер устройства"),
        ("overflow", "iconst r1, 0x100000000", "Число вне диапазона"),
        ("badcall", "call r1, sum, r2", "Неверные регистры аргументов sum"),
    )
    for name, instruction, message in cases:
        source = temp / (name + ".asm")
        source.write_text(
            f".func main() -> i\n.regs i, i\n{instruction}\nret r1\n.end\n",
            encoding="utf-8",
        )
        files.append((source.name, source))
        commands += [
            "cls",
            f"asm a:/{source.name} ex/mixed/sum.asm -nostdlib -o greet.d2 --symbols",
            f"?{source.name}(3): {message}",
        ]
    commands += ["cls", "greet", "?Привет, PekOS!", "cls"]
    return files, "\n".join(commands)


def check_editor(temp):
    disk = temp / "ide.img"
    assembly = get(disk, "home/documents/d2ir/main.asm", temp / "main.asm")
    edited = b"\n    iconst r2, 0\n    CALL r2, puts, r1 ; call r2, puts, r1\n"
    if edited not in assembly:
        raise SystemExit("Проверьте подсказку ASM, переход к исходнику и копирование")
    project = "home/documents/hello/"
    sample = get(disk, project + "sample.c", temp / "sample.c")
    if sample != b"int main(void) {\n    return 0;\n}":
        raise SystemExit("Автоотступ или парная скобка изменили текст")
    rules = get(disk, project + "Makefile", temp / "Makefile")
    if b"\n\t $(LD) " not in rules:
        raise SystemExit("Редактор не сохранил табуляцию перед командой MAKE")
    symbols = get(disk, project + "hello.map", temp / "hello.map")
    if not symbols.startswith(b"# D2IR ") or b" sum\n" not in symbols:
        raise SystemExit("В карте нет функции второго модуля")
    user_map = get(disk, "peer.map", temp / "peer.map")
    if user_map != (ROOT / "system/tests/dev/document.lua").read_bytes():
        raise SystemExit("Сборка заменила пользовательский файл .map")


def quick(guest):
    with tempfile.TemporaryDirectory(dir=OUT) as folder:
        temp = Path(folder)
        blank = temp / "bad.img"
        blank.write_bytes(bytes(2880 * 512))
        # Files saved by an external editor on Windows
        for src in (
            "system/examples/dev/counter.lua",
            "system/tests/dev/peer.c",
            "system/examples/dev/asm/hello.asm",
        ):
            text = (ROOT / src).read_text(encoding="utf-8")
            (temp / Path(src).name).write_bytes(
                text.replace("\n", "\r\n").encode("utf-8-sig")
            )
        asm_files, asm_commands = assembly_cases(temp)
        volume(
            temp / "extra.img",
            medium="data",
            files=[
                ("language.lua", ROOT / "system/tests/dev/language.lua"),
                ("document.lua", ROOT / "system/tests/dev/document.lua"),
                ("peer.c", temp / "peer.c"),
                ("counter.lua", temp / "counter.lua"),
                ("hello.asm", temp / "hello.asm"),
                *asm_files,
                ("bad.img", blank),
            ],
        )
        commands = f"""@insert:{temp.name}/extra.img
a:/language.lua
?LUA OK
cls
lua a:/language.lua
?LUA OK
@eject
@insert:tools.img
@setup
@eject
{sessions()}
@edit
@insert:{temp.name}/extra.img
copy a:/bad.img bad.img
copy a:/counter.lua counter.lua
@ok
{asm_commands}
lua a:/language.lua
?LUA OK
cls
copy a:/document.lua peer.map
@ok
cc a:/peer.c --symbols -o peer.d2
@ok
copy a:/document.lua ex/document.lua
@ok
lua a:/language.lua -o ex/lang.d2
@ok
@eject
ex/lang peer.d2
?LUA OK
cls
lua ex/sum.lua -o plain.d2 --plain
?Циклов D2IR   0
lua ex/sum.lua -o fast.d2
?Циклов D2IR   1
plain 60000
?1 + ... + 60000 = 1800030000
cls
fast 60000
?1 + ... + 60000 = 1800030000
lua ex/notes.lua -o notes.d2
@notes
lua counter.lua -o counter.d2
@window
@restart
@desk
@restart
@assembly
@restart
home/documents/d2ir/main.d2
?Привет, PekOS!
cd ex/mixed
make
?Собрано целей   3
mixed
?C + D2IR = 42
cd C:/
@ide
@save {temp.name}/ide.img
@restart
ex/hello.d2
?Привет из PekOS!
cd ex/project
make
?Собрано целей   3
@insert main.c #define LIMIT 15
make
?Собрано целей   2
make
?Изменений нет
hello
?1 + ... + 15 = 120
cls
ld -r sum.o -o sum.a
ld main.o sum.a -o lib.d2 --map symbols.map
lib
?1 + ... + 15 = 120
@ok
ld main.o -o hello.d2
?Нет определения
ld main.o sum.o sum.o -o hello.d2
?Повторное определение
cc main.c -o ./MAIN.C
?Выход совпадает
cls
hello
?1 + ... + 15 = 120
@insert disk.lst file SUM.D2 C:/fast.d2
make disk.img
?D2FS
@blank
@protect c:/bad.img
@write disk.img
mkdir c:/temp/hello
copy c:/ex/hello.d2 c:/temp/hello/start.d2
echo entry=start.d2 > c:/temp/hello/package.app
mkdisk --app c:/temp/hello -o a:/hello.pek
?Собран a:/hello.pek
mkdir c:/temp/series
copy c:/ex/sum.lua c:/temp/series/series.lua
echo entry=series.lua > c:/temp/series/package.app
mkdisk --app c:/temp/series -o a:/series.pek
?Собран a:/series.pek
@exportapp
@transfer
a:/hello
?1 + ... + 15 = 120
cls
a:/sum 20
?1 + ... + 20 = 210
@ok
@receiveapp"""
        result = guest("blank", commands, SYSTEM, log="quick.log")
        check_editor(temp)
    screenshot(
        "window", "clicked", "source", "error", "output", "properties", "programs"
    )

    def work(program):
        line = next(
            s for s in result if s.startswith("D2_DEV  " + program + " 60000  ")
        )
        return int(line.split()[-2])

    slow, fast = work("plain"), work("fast")
    if fast >= slow:
        raise SystemExit("Специализация числового цикла Lua не уменьшила работу гостя")
    print(
        f"Lua, сумма 1..60000 с запуском, бюджет гостя {slow} → {fast}, в {slow / fast:.2f} раза меньше"
    )
    print(
        "Оба редактора, C, ASM, Lua, зависимости, окно, FM и диск для второго ПК проверены"
    )


def decode(temp, names):
    import os
    import subprocess
    from dev_sources import CODE
    from toolchain import CLANG

    program = temp / ("decoder.exe" if os.name == "nt" else "decoder")
    subprocess.run(
        [
            CLANG,
            "-std=c11",
            "-DD2_NATIVE",
            "-I",
            CODE,
            "-I",
            OUT,
            CODE / "image.c",
            ROOT / "system/tests/dev/decoder.c",
            "-o",
            program,
        ],
        check=True,
    )
    images = [f"{compiler}-{name}.d2" for name in names for compiler in ("cc", "llvm")]
    images.append("instructions.d2")
    with (temp / "decoded.txt").open("wb") as stream:
        subprocess.run([program, *images], cwd=temp, stdout=stream, check=True)


def compare(guest):
    import os
    import shutil
    import subprocess
    from test_d2cc import WORK, CASES, native_values
    from toolchain import build_compiler

    WORK.mkdir(parents=True, exist_ok=True)
    names = (
        "bulk",
        "stack",
        "records",
        "decimal",
        "single",
        "jumps",
        "wide",
        "wide_calls",
        "division",
        "varargs",
        "libc_heap",
        "libc_numbers",
        "libc_text",
    )
    with tempfile.TemporaryDirectory(dir=OUT) as folder:
        temp = Path(folder)
        files = [(name + ".c", CASES / (name + ".c")) for name in names]
        files.append(("instructions.asm", ROOT / "system/tests/dev/instructions.asm"))
        volume(temp / "cases.img", medium="data", files=files)
        lines = ["@insert:tools.img", "@setup", "@insert:" + temp.name + "/cases.img"]
        for name in names:
            lines += [f"cc a:/{name}.c --ram 1048576 -o {name}.d2", "@ok"]
        lines += [
            "asm a:/instructions.asm -nostdlib -o instructions.d2",
            "@ok",
            "@save " + temp.name + "/result.img",
        ]
        guest("blank", "\n".join(lines), SYSTEM)
        get(temp.name + "/result.img", "instructions.d2", temp / "instructions.d2")
        expected = []
        compiler = build_compiler()
        for name in names:
            source = CASES / (name + ".c")
            get(temp.name + "/result.img", name + ".d2", temp / ("cc-" + name + ".d2"))
            subprocess.run(
                [
                    compiler,
                    "-O2",
                    source,
                    "--ram",
                    "1048576",
                    "-o",
                    temp / ("llvm-" + name + ".d2"),
                ],
                cwd=ROOT,
                check=True,
                stdout=subprocess.DEVNULL,
            )
            values = (
                list(range(8))
                if name in ("libc_heap", "libc_numbers")
                else native_values(source)
            )
            expected.append(" ".join([name, *map(str, values)]))
        decode(temp, names)
        exe = shutil.which(os.getenv("LUAJIT", "luajit"))
        proc = subprocess.run(
            [exe, "system/tests/dev/compare.lua", temp.relative_to(ROOT).as_posix()],
            cwd=ROOT,
            input=("\n".join(expected) + "\n").encode(),
            stdout=subprocess.PIPE,
        )
        print(proc.stdout.decode(), end="")
        proc.check_returncode()
        (OUT / "compare.log").write_bytes(proc.stdout)


def check_art(actual):
    import re

    # Guest ART writes byte strings. The external generator writes numeric arrays.
    def unpack(data):
        parts = re.split(rb"static (?:const )?unsigned char [^=]+=", data)
        result = [re.findall(rb"ICON_[A-Z_]+", parts[0])]
        for part in parts[1:]:
            init = part.split(b";", 1)[0]
            literals = re.findall(rb"\\([0-7]{3})", init)
            result.append(
                bytes(int(v, 8) for v in literals)
                if literals
                else bytes(map(int, re.findall(rb"[0-9]+", init)))
            )
        return result

    expected = unpack((BUILD / "desk_art.h").read_bytes())
    if len(expected) != 5 or unpack(actual) != expected:
        raise SystemExit("Одни и те же исходные рисунки дали разные ресурсы PekOS")


def system_build(guest):
    guest(
        "blank",
        f"""{INSTALL}
cd src
@insert os/version.h #define D2_OS_NAME "PekOS LAB"
make
@save lab-hdd.img
@ok
?out/os.img
make
@ok
?Изменений нет
@blank16
@write out/os.img
@reboot
ver
?PekOS LAB
echo print(314*2) > test.lua
test.lua
?628
@ok
dir apps
?notepad.d2
@desktop""",
        SYSTEM,
        log="system-test.log",
    )
    with tempfile.TemporaryDirectory(dir=OUT) as folder:
        check_art(get("lab-hdd.img", "SRC/OUT/desk_art.h", Path(folder) / "art.h"))
    get("lab-hdd.img", "SRC/OUT/os.img", OUT / "lab.img")
    system.disk_space(OUT / "lab.img")
    guest("lab-hdd.img", f"ver\n?PekOS {system.version()}\n@ok")
    (OUT / "lab-hdd.img").unlink()
    screenshot("desktop", "version")
    print("Собраны и проверены PekOS LAB и PekOS. Исходный HDD загружается независимо")


def lua_build(guest):
    guest(
        "blank",
        f"""{INSTALL}
cd src
make -f tools.mk
@save lua-hdd.img
@ok
?Собрано целей
cls
out/make.d2 -f lua.mk LD=out/ld.d2
@save lua-hdd.img
@ok
?Собрано целей
ren c:/apps/dev/bin/lua.d2 c:/apps/dev/bin/orig.d2
@ok
out/lua.d2 ../ex/sum.lua -o out/test.d2
?Циклов D2IR   1
out/test.d2 100
?1 + ... + 100 = 5050
out/lua.d2 ../ex/house.lua -o out/house.d2
@ok
out/house.d2
?Вставьте Creative USB
cd ../ex/project
make
../../src/out/mkdisk.d2 disk.lst -o disk.img
@blank
@write disk.img
a:/hello
?1 + ... + 10 = 55
@ok""",
        SYSTEM,
        log="lua-test.log",
    )
    get("lua-hdd.img", "SRC/OUT/lua.d2", OUT / "guest-lua.d2")
    (OUT / "lua-hdd.img").unlink()
    print("Гостевые сборки Lua, LD, MAKE и MKDISK проверены")
