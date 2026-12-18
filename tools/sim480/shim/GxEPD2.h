/* Stand-in for GxEPD2.h on a PC: the colour names, nothing else. */
#ifndef SIM709_GXEPD2_H
#define SIM709_GXEPD2_H
#define GxEPD_BLACK  0x0000
#define GxEPD_WHITE  0xFFFF
#define GxEPD_RED    0xF800
#define GxEPD_YELLOW 0xFFE0
#define GxEPD_GREEN  0x07E0
#define GxEPD_BLUE   0x001F
#define GxEPD_ORANGE 0xFD20
// GxEPD2's light grey: the E1002's pale slate ink (LUT slot 7) when the
// panel's faster waveform is built, which the simulator never does
#define GxEPD_LIGHTGREY 0xC618
#endif
