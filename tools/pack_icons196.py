#!/usr/bin/env python3
"""Pack the 196 px icons (icons/196x196/*.h in the assets library) into
icons/icons_196x196.h, the header the firmware includes. Run it after
changing one of them.
"""
import os
import re

from icon_codec import c_array, pack

HERE = os.path.dirname(os.path.abspath(__file__))
ICONS = os.path.join(HERE, "..", "platformio", "lib",
                     "esp32-weather-epd-assets", "icons")


def main():
    out = ["// The 196 px icons, packed (tools/pack_icons196.py; do not edit).",
           "#ifndef __ICONS_196x196_H__", "#define __ICONS_196x196_H__",
           "#include <Arduino.h>", '#include "packed_icon.h"', ""]
    folder = os.path.join(ICONS, "196x196")
    raw = packed = 0
    for f in sorted(os.listdir(folder)):
        if not f.endswith("_196x196.h"):
            continue
        name = f[:-2]
        text = open(os.path.join(folder, f), encoding="utf-8").read()
        body = text[text.index("{") + 1:text.rindex("}")]
        bits = bytes(int(b, 16) for b in re.findall(r"0x([0-9a-fA-F]{2})", body))
        assert len(bits) == 196 * 25, f
        runs = pack(bits, 25, 0xFF)
        out.append(c_array(name + "_runs", runs))
        out.append("constexpr PackedIcon196 %s = {%s_runs};" % (name, name))
        raw += len(bits)
        packed += len(runs)
    out.append("#endif")
    with open(os.path.join(ICONS, "icons_196x196.h"), "w", newline="\n") as f:
        f.write("\n".join(out) + "\n")
    print("%d KB packed to %d KB" % (raw // 1024, packed // 1024))


if __name__ == "__main__":
    main()
