"""Build a matching disk and source listings for debugging."""

import hashlib
import json
import shutil

from paths import BUILD
import system


def main():
    cc = system.guest_compiler()
    folder = BUILD / "symbols"
    folder.mkdir(parents=True, exist_ok=True)
    images = {}

    def compile_program(name, *files, **options):
        listing = folder / (name + ".lst")
        options["flags"] = (*options.get("flags", ()), "--listing", listing)
        options["force"] = True
        image = cc(name, *files, **options)
        images[name] = image
        return image

    system.build(compile_program, demo=True)
    labels = {}
    for name, image in images.items():
        # The app descriptor is added after compilation.
        digest = hashlib.sha256(image.read_bytes()).hexdigest()
        labels[digest] = name
        listing = folder / (name + ".lst")
        with listing.open("r+b") as stream:
            if stream.read(14) != b"# D2IR sha256 ":
                raise ValueError(f"Unknown listing format: {listing}")
            stream.write(digest.encode("ascii"))

    target = BUILD / "media"
    target.mkdir(exist_ok=True)
    shutil.copyfile(system.DEMO, target / "hdd.img")
    shutil.copyfile(system.IMAGE, target / "install.img")
    manifest = {
        "name": "PekOS", "version": system.version(),
        "disk": "hdd.img", "installer": "install.img", "labels": "images.json",
        "automation": {"prompt": ">", "shellMask": 256, "boot": "desktop"},
    }
    for name, data in (("manifest", manifest), ("images", labels)):
        (target / (name + ".json")).write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8")
    print(target)


if __name__ == "__main__":
    main()
