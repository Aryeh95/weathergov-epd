# PlatformIO pre-build script: maps GxEPD_LIGHTGREY (0xC618) to color index
# 0x07 in GxEPD2_7C::color7() so the reTerminal E1002's 7.3in GDEP073E01
# (whose _convert_to_native() already passes 0x07 through to native LUT
# slot 7) can address both extra programmable LUT slots (4 = GxEPD_ORANGE,
# 7 = GxEPD_LIGHTGREY / Pale Slate) alongside the 6 stock Spectra 6 inks.
Import("env")
import os

HEADER = os.path.join(env.subst("$PROJECT_LIBDEPS_DIR"), env.subst("$PIOENV"),
                      "GxEPD2", "src", "GxEPD2_7C.h")
ANCHOR = "        case GxEPD_ORANGE: cv7 = 0x06; break;"
INSERT = "        case GxEPD_LIGHTGREY: cv7 = 0x07; break; // slot 7 (patch_gxepd2_e6.py)"
TAG = "patch_gxepd2_e6.py"

if os.path.isfile(HEADER):
    with open(HEADER, "rb") as f:
        raw = f.read().decode("utf-8")
    nl = "\r\n" if "\r\n" in raw else "\n"
    if TAG not in raw:
        lines = raw.split(nl)
        hits = [i for i, l in enumerate(lines) if l == ANCHOR]
        if len(hits) == 1:
            lines.insert(hits[0] + 1, INSERT)
            with open(HEADER, "wb") as f:
                f.write(nl.join(lines).encode("utf-8"))
            print("patch_gxepd2_e6: added GxEPD_LIGHTGREY -> 0x07 in " + HEADER)
        else:
            print("patch_gxepd2_e6: WARNING: anchor not found (%d matches) in %s" % (len(hits), HEADER))
