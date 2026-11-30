# PlatformIO pre-build script: takes the POWER SETTING command out of
# GxEPD2_4G's GDEY075T7 driver (the 7.5in panel in its four greys: the
# TRMNL kit's EE04 and the reTerminal E1001, -D GREYS_75).
#
# The driver sets VGH/VGL +-20 V, VDH/VDL +-15 V and VDHR 4.2 V. Good
# Display's spec gives VDH/VDL +-14 V, and on some panels the greys turn
# black after a few hundred refreshes at these values
# (pull request ZinggJM/GxEPD2_4G#1, https://github.com/ZinggJM/GxEPD2_4G/pull/1).
# Seen on the kit 2026-11-29: light grey measured 26 % of the way from black to white,
# dark grey 11 %. Without the command the panel keeps its own stored
# values, and the same test card measured 64 % and 19 %, as when the greys
# were first calibrated. 14 V alone gave 29 % and 12 %.
#
# GxEPD2_4G takes no issues or pull requests, so the change is made here,
# on the copy PlatformIO downloads into .pio/libdeps. Builds without
# GxEPD2_4G, and copies already patched, are left alone.
Import("env")
import os

DRIVER = os.path.join(env.subst("$PROJECT_LIBDEPS_DIR"), env.subst("$PIOENV"),
                      "GxEPD2_4G", "src", "gdey", "GxEPD2_750_GDEY075T7.cpp")
POWER = [
    "  _writeCommand(0x01); // POWER SETTING",
    "  _writeData (0x07); // enable internal",
    "  _writeData (0x07); // VGH=20V,VGL=-20V",
    "  _writeData (0x3f); // VDH=15V",
    "  _writeData (0x3f); // VDL=-15V",
    "  _writeData (0x09); // VDHR=4.2V",
]
TAG = "left out by scripts/patch_gxepd2_4g.py"
MARK = ("  // POWER SETTING " + TAG + ": the panel's own values"
        " (ZinggJM/GxEPD2_4G pull request #1)")

if os.path.isfile(DRIVER):
    with open(DRIVER, "rb") as f:
        raw = f.read().decode("utf-8")
    nl = "\r\n" if "\r\n" in raw else "\n"
    lines = raw.split(nl)
    if not any(TAG in l for l in lines):
        found = [i for i in range(len(lines) - len(POWER) + 1)
                 if lines[i:i + len(POWER)] == POWER]
        if len(found) == 1:
            i = found[0]
            lines[i:i + len(POWER)] = [MARK]
            with open(DRIVER, "wb") as f:
                f.write(nl.join(lines).encode("utf-8"))
            print("patch_gxepd2_4g: POWER SETTING taken out of " + DRIVER)
        else:
            # a different GxEPD2_4G version: say so rather than guess
            print("patch_gxepd2_4g: WARNING: POWER SETTING block not found "
                  "(%d matches) in %s; the 7.5in greys may turn dark" % (len(found), DRIVER))
