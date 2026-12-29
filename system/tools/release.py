"""Build from a Git archive and check release contents."""

from contextlib import contextmanager
import json
import os
from pathlib import Path
import subprocess
import tempfile
import zipfile

from manifest import describe, digest, parts
from paths import ROOT, BUILD

TARGETS = {"dev": ("development", "package"), "pekos": ("package_pekos", "pekos")}
DIST = ROOT / "dist"


def dev_info():
    from app_package import metadata

    return metadata((ROOT / "system/dev/package.app").read_bytes(), online=True)


def version(product):
    if product == "computer":
        return (ROOT / "computer/VERSION").read_text().strip()
    if product == "dev":
        return dev_info()["version"]
    if product != "pekos":
        raise ValueError(f"Неизвестный продукт {product}")
    import system
    return system.version()


def metadata(product, commit):
    number = version(product)
    title = "PekOS" if product == "pekos" else "Peka Dev"
    requires = {"computer": "0.12.0"}
    includes = {}
    if product == "dev":
        includes["pekos_src"] = version("pekos")
        requires = {"pekos": dev_info()["requires"]}
    return dict(format=1, product=product, title=f"{title} {number}", version=number,
                commit=commit, requires=requires, includes=includes, local=False)


def archives(product):
    name = "PekOS" if product == "pekos" else "PekaDev"
    return {product: f"{name}-{version(product)}.zip"}


def image_info(image, output=None):
    if not image.startswith(b"D2B1") or len(image) % 512 or len(image) > 16 * 1024**2:
        raise ValueError("Повреждён установочный диск PekOS")
    return parts(image, "install.img", output)


def check_zip(path, kind):
    """Run the content check independently of the packager, even for local builds."""
    licenses = {"LICENSE": "LICENSE"}
    disks = set()
    required = set()
    if kind == "dev":
        required.update(("dev.pek", "src/readme.txt"))
        licenses.update(
            {
                "lua.txt": "core/lua/COPYRIGHT",
                "xcc.txt": "system/dev/cc/xcc/LICENSE",
                "ASSETS.md": "system/ASSETS.md",
                "OFL-Unifont.txt": "computer/licenses/OFL-Unifont.txt",
            }
        )
    elif kind == "pekos":
        disks = {"install.img", "hdd.img"}
        licenses.update(
            {
                "ASSETS.md": "system/ASSETS.md",
                "OFL-Unifont.txt": "computer/licenses/OFL-Unifont.txt",
            }
        )
    else:
        raise ValueError(f"Неизвестный архив {kind}")

    with zipfile.ZipFile(path) as z:
        names = z.namelist()
        if len(set(n.casefold() for n in names)) != len(names) or z.testzip():
            raise ValueError(f"Повреждён архив или повторяются имена в {path.name}")
        missing = (required | disks | licenses.keys()) - set(names)
        if missing:
            raise ValueError(f"В {path.name} нет {sorted(missing)}")
        for entry in names:
            if (
                "\\" in entry
                or ":" in entry
                or any(not p or p.startswith(".") for p in entry.split("/"))
                or entry.lower().endswith(
                    (".pak", ".wad", ".zip", ".key", ".pem", ".exe", ".dll")
                )
                or (entry.lower().endswith((".img", ".d2")) and entry not in disks)
                or (
                    kind == "dev"
                    and entry not in required
                    and entry not in licenses
                    and not entry.startswith("src/")
                )
            ):
                raise ValueError(f"Лишний файл в {path.name}   {entry}")
        for dest, src in licenses.items():
            if z.read(dest) != (ROOT / src).read_bytes():
                raise ValueError(f"Проверьте лицензию {dest}")
        if kind == "pekos":
            return image_info(z.read("install.img"))


def manifest(product, commit, folder):
    data = metadata(product, commit)
    data["files"] = []
    for kind, name in archives(product).items():
        path = folder / name
        update = check_zip(path, kind)
        if update:
            data["image"] = update
        data["files"].append(describe(name, path.read_bytes()))
    return data


def write_or_check(folder, product, commit, *, write=False):
    data = manifest(product, commit, folder)
    raw = (json.dumps(data, ensure_ascii=False, indent=2) + "\n").encode()
    sums = "".join(f"{f['sha256']}  {f['name']}\n" for f in data["files"])
    sums += f"{digest(raw)}  manifest.json\n"
    for name, content in (("manifest.json", raw), ("SHA256SUMS", sums.encode())):
        path = folder / name
        if write:
            path.write_bytes(content)
        elif path.read_bytes() != content:
            raise ValueError(f"Не совпадает {name} в {folder}")
    expected = {f["name"] for f in data["files"]} | {"manifest.json", "SHA256SUMS"}
    if {p.name for p in folder.iterdir()} != expected or any(
        p.is_symlink() for p in folder.iterdir()
    ):
        raise ValueError(f"Проверьте состав каталога {folder}")
    return data


def git(*args):
    return subprocess.check_output(["git", *args], cwd=ROOT, text=True).strip()


@contextmanager
def snapshot(commit):
    BUILD.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=BUILD, prefix="release-") as tmp:
        folder = Path(tmp)
        # A Git archive excludes compiler caches, local disks and neighboring builds.
        source = folder / "source.zip"
        git("archive", "--format=zip", f"--output={source}", commit)
        with zipfile.ZipFile(source) as z:
            z.extractall(folder)
        env = os.environ.copy()
        env.pop("PYTHONPATH", None)
        env.pop("PEKA_WORKSPACE", None)
        llvm = ROOT / ".local/llvm/lib/cmake/llvm"
        if (llvm / "LLVMConfig.cmake").is_file():
            env.setdefault("LLVM_DIR", str(llvm))
        yield folder, env
