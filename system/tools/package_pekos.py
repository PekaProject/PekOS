"""Build the installation floppy and a preinstalled hard drive."""

from archives import ROOT, pack
import system


def pekos():
    system.build(system.guest_compiler(), demo=True)
    return pack("PekOS", system.version(), {"install.img": system.IMAGE, "hdd.img": system.DEMO,
                                   "ASSETS.md": ROOT / "system/ASSETS.md",
                                   "OFL-Unifont.txt": ROOT / "computer/licenses/OFL-Unifont.txt"},
                "system/README.md")


if __name__ == "__main__":
    pekos()
