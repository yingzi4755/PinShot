"""Pack the shared PNG as an icon group for the Windows linker."""
from pathlib import Path
from struct import pack


def resource(kind, number, data, flags=0x1030):
    header = pack("<IIHHHHIHHII", len(data), 32, 0xFFFF, kind, 0xFFFF, number,
                  0, flags, 0, 0, 0)
    return header + data + bytes(-len(data) % 4)


png = Path("../docs/icon.png").read_bytes()
assert png[16:24] == pack(">II", 256, 256)
group = pack("<HHHBBBBHHIH", 0, 1, 1, 0, 0, 0, 0, 1, 32, len(png), 1)
Path("icon.res").write_bytes(resource(0, 0, b"", 0) + resource(3, 1, png) +
                             resource(14, 101, group))
