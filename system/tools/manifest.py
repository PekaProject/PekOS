"""Record versions, checksums and file chunks in PekOS catalogs."""

import hashlib
from pathlib import Path

VERSION = r"(?:0|[1-9][0-9]{0,2})"
PART = 512 * 1024


def digest(data):
    return hashlib.sha256(data).hexdigest()


def describe(name, data):
    return dict(name=name, size=len(data), sha256=digest(data))


def parts(image, filename, output=None):
    info = describe(filename, image)
    info["parts"] = []
    for pos in range(0, len(image), PART):
        block = image[pos : pos + PART]
        name = f"{Path(filename).stem}-{pos // PART:02d}.part"
        info["parts"].append(describe(name, block))
        if output:
            (output / name).write_bytes(block)
    return info
