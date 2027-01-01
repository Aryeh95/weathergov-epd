# PC preview of the 1600x1200 layout

The GDEB0709E01 takes about half a minute to refresh, and for a long time
there was no panel to refresh at all. This folder builds the firmware's own
drawing code for a PC and saves what it draws as pictures, so the layout can
be looked at and changed without the hardware.

It compiles the same `renderer709.cpp` and `epd709.cpp` that go into the
firmware. Only the panel is replaced (the frame is written to a file
instead of being sent over SPI), along with the few Arduino and ESP32
headers the code mentions (`shim/`).

## Running it

```
pip install pillow numpy
python tools/sim709/build.py [output folder] [--balance] [--weather=<file>]
```

`--weather=` draws the weather in a file sim480 wrote (`SIM480_DUMP`, see
`tools/sim480/weather_dump.h`) instead of the sample, as `sim_weather.png`,
with a 24-hour graph (`SIM709_HOURS` for another length): the same weather
as the 800x480 previews. `tools/showcase.py` uses it for the README.

`--balance` white-balances the pictures to the same white as sim480's
(see its README): the panel's own white becomes that white and the inks
keep their measured relation to it. The README's preview is made with it.

It needs a C++17 compiler. `clang++` or `g++` on the path is used if there
is one. Otherwise point the `ZIG` environment variable at a Zig executable:
`pip install ziglang` brings one, as `ziglang/zig.exe` inside the package.

## What it writes

| File | What it shows |
|---|---|
| `sim_day.png` | An afternoon, no alerts |
| `sim_night.png` | The same day at 11:40 pm |
| `sim_alert1.png`, `sim_alert2.png`, `sim_alert4.png` | One, two and four alerts |
| `sim_status.png` | A failed request reported in the status line |
| `sim_stale.png` | The last weather drawn again during an outage, its time in red |
| `sim_gaps.png` | Readings that were not fetched, and a forecast two days short |
| `sim_nosensor.png` | No indoor sensor, with visibility in a cell of its own |
| `sim_error.png`, `sim_portal.png` | The error and setup screens |
| `sim_testcard.png`, `sim_testcard9.png`, `sim_testcard10.png` | The test cards of the `_testcard`, `_testcard9` and `_testcard10` builds |

Each comes twice. The plain file has the dots exactly as the panel is told
to set them, in the GDEB0709E01's measured inks, shown as they look beside
white paper: the panel's white reflects about half as much light as paper
and is a cool white, so the pictures look dim beside anything else on a
screen -- that is the panel. Its black is a true black and its blue a royal
blue. The inks were measured with the panel on OSPTEK's EPD0709A02
adapter; the EE02 drives it the same, within an average of dE 1.7 over the
test card's patches. Dot mixes on the glass come out darker than the average of their
inks (most where black meets white, or red meets yellow), which the
pictures show only where measured: the renderer tags every dot with the
screen it was drawn with (host builds only), and the `_blended` picture
paints each tagged screen in the colour measured on the panel for it
(`measured_mixes.json`, from flatbed scans of test cards 1 and 9),
interpolated along the measured shares of the same two inks. A screen of a
pair never measured keeps the plain average; measure it on a test card and
add it to the table. The `_blended` file averages them 2x2 in linear light,
which is closer to what the eye makes of 282 dots per inch from across a
desk.

## What it cannot tell you

Whether single dots hold their shape on real ink, how the inks look beside
each other, and whether the panel lights at all. That is what the test card
is for.

The sample weather is in `sim_main.cpp`. A few helper functions of
`display_utils.cpp` and `history.cpp` are repeated there in simplified form,
because those files need the ESP32's own headers.

## Comparing fonts

Set `SIM709_FONT` for sizes of 30 pixels and up and `SIM709_FONT_SMALL` for
the smaller faces. The defaults are `Bitter` and `NVJost`, respectively.
Each accepts `Bitter`, `NVJost`, `NVLegibleNext`, `NVNinePoint` or
`LodestarPlus`. For example, to render NV NinePoint headings with Jost labels
in PowerShell, run

```powershell
$env:SIM709_FONT = 'NVNinePoint'
$env:SIM709_FONT_SMALL = 'NVJost'
python tools/sim709/build.py --portrait --balance
```
