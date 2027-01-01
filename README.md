# weathergov-epd — e-paper weather display for ESP32

A low-power weather display for e-paper panels driven by an ESP32. It shows the current conditions, a graph of the next hours, the coming days and weather alerts. It wakes on a schedule, fetches the forecast over WiFi, redraws the panel and goes back to sleep, so a battery lasts months.

This is a fork of [lmarzen/esp32-weather-epd](https://github.com/lmarzen/esp32-weather-epd). Forecasts come from the free, keyless [weather.gov](https://www.weather.gov/documentation/services-web-api) API instead of OpenWeatherMap, everything is set up from a phone, and it runs on several ready-made Seeed devices as well as the original DIY build.

<img src="showcase/preview-e1002.png" />

<table>
  <tr>
    <td width="33%" align="center"><a href="#75-four-greys-trmnl-kit-reterminal-e1001"><img src="showcase/preview-75-grey.png" width="280" alt="7.5&quot; four greys" /></a></td>
    <td width="33%" align="center"><a href="#75-black-and-white-1-bit"><img src="showcase/preview-75-bw.png" width="280" alt="7.5&quot; black and white" /></a></td>
    <td width="33%" align="center"><a href="#75-three-colour-blackwhitered"><img src="showcase/preview-75-3c.png" width="280" alt="7.5&quot; three-colour" /></a></td>
  </tr>
  <tr>
    <td width="33%" align="center">7.5" four greys</td>
    <td width="33%" align="center">7.5" black and white</td>
    <td width="33%" align="center">7.5" three-colour</td>
  </tr>
  <tr>
    <td width="33%" align="center"><a href="#73-full-colour-reterminal-e1002"><img src="showcase/preview-e1002.png" width="280" alt="7.3&quot; full colour (reTerminal E1002)" /></a></td>
    <td width="33%" align="center"><a href="#709-high-resolution-colour-xiao-ee02"><img src="showcase/preview-gdeb0709e01.png" width="280" alt="7.09&quot; high-resolution colour (XIAO EE02)" /></a></td>
    <td width="33%" align="center"><a href="#426-four-greys-xiao-ee05"><img src="showcase/preview-ee05-426-home.png" width="280" alt="4.26&quot; four greys (XIAO EE05)" /></a></td>
  </tr>
  <tr>
    <td width="33%" align="center">7.3" full colour (reTerminal E1002)</td>
    <td width="33%" align="center">7.09" high-resolution colour (XIAO EE02)</td>
    <td width="33%" align="center">4.26" four greys (XIAO EE05)</td>
  </tr>
</table>

*The previews are drawn by the firmware's own rendering code on a PC (see [Previewing layouts on a PC](#previewing-layouts-on-a-pc)), all from the same weather: New York, at 3:30 pm on November 25, 2026, under a high wind warning, as weather.gov and Open-Meteo forecast it then. They use each panel's measured inks, white-balanced to one common white, the way your eye adjusts to a panel in a room. Side by side, the colour panels look darker than the monochrome ones: they reflect less light.*

## Contents

- [Highlights](#highlights)
- [Supported hardware](#supported-hardware)
- [Layouts](#layouts)
- [Building and flashing](#building-and-flashing)
  - [Build targets](#build-targets)
  - [Compile-time settings](#compile-time-settings)
  - [Flashing over USB](#flashing-over-usb)
  - [Updates over WiFi](#updates-over-wifi)
- [Setup from your phone](#setup-from-your-phone)
- [Configuration reference (config.json)](#configuration-reference-configjson)
- [Assembly](#assembly)
  - [DIY: FireBeetle ESP32 and a 7.5" or 7.3" panel](#diy-firebeetle-esp32-and-a-75-or-73-panel)
  - [Seeed reTerminal E1001 / E1002](#seeed-reterminal-e1001--e1002)
  - [Seeed XIAO EE02 with the 7.09" panel](#seeed-xiao-ee02-with-the-709-panel)
  - [Seeed XIAO EE05 with the 4.26" panel](#seeed-xiao-ee05-with-the-426-panel)
- [Previewing layouts on a PC](#previewing-layouts-on-a-pc)
- [Troubleshooting](#troubleshooting)
- [Licensing and credits](#licensing-and-credits)

## Highlights

- **No API keys or accounts.** weather.gov supplies the hourly and daily forecasts and the alerts (US only). [Open-Meteo](https://open-meteo.com/), also free and keyless, supplies the current conditions, UV and air quality. The forecast can come from Open-Meteo instead, for anywhere in the world, or from the [Israel Meteorological Service](https://ims.gov.il/en). Optional keys add official US air quality ([AirNow](https://docs.airnowapi.org/)) and pollen ([Google](https://developers.google.com/maps/documentation/pollen)).
- **Phone setup, no code editing.** A fresh device opens a WiFi hotspot with a setup page. Every runtime setting can be changed later from a web portal, including firmware updates over WiFi. A USB cable is needed only for the first flash.
- **Layouts for each panel.** The 800×480 layout runs in four greys on 7.5" monochrome panels (with a second text-forecast page), and in three-colour or full-colour where the panel has colour inks. The 7.09" and 4.26" panels each have a layout of their own.
- **14 widgets.** Sunrise and sunset (computed on the device), humidity, dew point, heat stress, wind, UV, pressure with its trend, air quality, visibility, moon phase, pollen, and indoor temperature and humidity from an optional sensor.
- **It copes with outages.** The device connects to the strongest access point on mesh networks, and its error screens say why WiFi failed. It retries every 15 minutes. During a short outage the last forecast stays on screen, marked as old, before an error replaces it.
- **Long battery life.** About 14 µA asleep and a few seconds awake per update on the FireBeetle build. The battery level and its estimated days left are on screen, and a low-battery page protects the cell.
- **12 locales,** including Hebrew (right to left, with the Hebrew calendar and Shabbat times) and Polish.

## Supported hardware

**Which one for a new build?**

- **Ready-made:** a reTerminal E1001 (four greys) or E1002 (colour). Nothing to assemble.
- **A kit or your own case:** the XIAO EE04 with a 7.5" panel (the TRMNL kit) or the XIAO EE05 with the 4.26" one.
- **The FireBeetle is no longer recommended for new builds.** It stays supported, and it is the board for the black/white/red and seven-colour panels. Its 4 MB of flash have room for one language, and it has no memory for the four-grey layout.

> **Affiliate disclosure:** the Seeed Studio links and the AliExpress sensor links in this README are affiliate links. If you buy through them, this project may earn a commission, at no extra cost to you. The DFRobot links are the upstream author's affiliate links.

> **Before buying the EE02 or the 7.09" kit:** some panels have failed on boards with the same capacitors. See the [known issue](#seeed-xiao-ee02-with-the-709-panel).

| Device | Panel | Layout | Assembly | Build target |
|---|---|---|---|---|
| [Seeed reTerminal E1002](https://www.seeedstudio.com/reTerminal-E1002-p-6533.html?sensecap_affiliate=CriJ13z&referring_service=link) | built-in 7.3" Spectra 6 | [7.3" full colour](#73-full-colour-reterminal-e1002) | none | `seeed_reterminal_e1002` |
| the same | built-in 7.3" Spectra 6 | [4.26" layout in colour](#426-layout-in-colour-reterminal-e1002) | none | `seeed_reterminal_e1002_426c` |
| [Seeed reTerminal E1001](https://www.seeedstudio.com/reTerminal-E1001-p-6534.html?sensecap_affiliate=CriJ13z&referring_service=link) | built-in 7.5" monochrome | [7.5" four greys](#75-four-greys-trmnl-kit-reterminal-e1001) | none | `seeed_reterminal_e1001_grey` (1-bit: `seeed_reterminal_e1001`) |
| [TRMNL 7.5" (OG) DIY kit](https://www.seeedstudio.com/TRMNL-7-5-Inch-OG-DIY-Kit-p-6481.html?sensecap_affiliate=CriJ13z&referring_service=link): Seeed XIAO ePaper Display Board EE04 | 7.5" 800×480 monochrome (GDEY075T7 class) | [7.5" four greys](#75-four-greys-trmnl-kit-reterminal-e1001) | none | `seeed_xiao_ee04_grey` (1-bit: `seeed_xiao_ee04`) |
| [Seeed XIAO ePaper Display Board EE02](https://www.seeedstudio.com/XIAO-ePaper-Display-Board-ESP32-S3-EE02-p-6639.html?sensecap_affiliate=CriJ13z&referring_service=link), alone or in the [7.09" DIY kit](https://www.seeedstudio.com/XIAO-ePaper-DIY-Kit-7-09inch-Color-ePaper-Display-p-7074.html?sensecap_affiliate=CriJ13z&referring_service=link) | [7.09" 1600×1200 Spectra 6](https://www.seeedstudio.com/7-09-spectratm-6-E-Ink-p-7073.html?sensecap_affiliate=CriJ13z&referring_service=link) (Good Display GDEB0709E01) | [7.09" high resolution](#709-high-resolution-colour-xiao-ee02) | [Panel, optional sensor](#seeed-xiao-ee02-with-the-709-panel) | `seeed_xiao_ee02_709` |
| [Seeed XIAO ePaper Display Board EE05](https://wiki.seeedstudio.com/epaper_ee05?sensecap_affiliate=CriJ13z&referring_service=link) | [Seeed 4.26" 800×480 monochrome](https://www.seeedstudio.com/4-26-Monochrome-SPI-ePaper-Display-p-6398.html?sensecap_affiliate=CriJ13z&referring_service=link) (Good Display GDEQ0426T82) | [4.26" four greys](#426-four-greys-xiao-ee05) | [Printed case](#seeed-xiao-ee05-with-the-426-panel) | `seeed_xiao_ee05` |
| DFRobot FireBeetle 2 ESP32-E + DESPI-C02 adapter | 7.5" 800×480 black and white (Waveshare v2, Good Display GDEY075T7) | [7.5" black and white (1-bit)](#75-black-and-white-1-bit) | [Wiring](#diy-firebeetle-esp32-and-a-75-or-73-panel) | `dfrobot_firebeetle2_esp32e` |
| the same | 7.5" 800×480 black/white/red (Waveshare B, Good Display GDEY075Z08) | [7.5" three-colour](#75-three-colour-blackwhitered) | Wiring | `dfrobot_firebeetle2_esp32e` |
| the same | 7.5" 640×384 black and white (v1, GDEW075T8) | reduced 800×480 layout | Wiring | `dfrobot_firebeetle2_esp32e` |
| FireBeetle 2 ESP32-E + **DESPI-C73** adapter | 7.3" 800×480 seven-colour (Waveshare F / GDEY073D46, Spectra 6 GDEP073E01 or [Seeed's](https://www.seeedstudio.com/7-3inch-Six-Color-eInk-ePaper-Display-with-800x480-Pixels-p-6567.html?sensecap_affiliate=CriJ13z&referring_service=link)) | [7.3" full colour](#73-full-colour-reterminal-e1002) | Wiring | `dfrobot_firebeetle2_esp32e` |

The DIY build takes an optional [BME280](https://s.click.aliexpress.com/e/_c3tnfFRw), BME680 or [SHT40/41/45](https://s.click.aliexpress.com/e/_c4MfhsCC) indoor sensor. The reTerminals have an SHT4x built in, and the XIAO boards take an optional SHT40/41/45. The SHT page also sells the SHT30, SHT31 and SHT35, which **do not work** with this firmware: choose SHT40, SHT41 or SHT45.

## Layouts

### 7.5" four greys (TRMNL kit, reTerminal E1001)

<table>
  <tr>
    <th width="50%">Now</th>
    <th width="50%">Forecast</th>
  </tr>
  <tr>
    <td width="50%" align="center"><img src="showcase/preview-75-grey.png" width="400" alt="7.5&quot; four greys — Now page" /></td>
    <td width="50%" align="center"><img src="showcase/preview-75-grey-forecast.png" width="400" alt="7.5&quot; four greys — Forecast page" /></td>
  </tr>
</table>

The four-grey builds (`seeed_xiao_ee04_grey` and `seeed_reterminal_e1001_grey`) share the English and Hebrew dashboard with the 7.3" E1002 and 7.5" black/white/red panel. The header groups estimated days remaining with battery percentage. An alert strip shows the warnings with when each ends, or both ends of one still to come ("Thu 10am-Fri 1am"). A failed alert check is labelled separately, and cached pages keep the original update time.

The portal still controls the two widget columns (five or six rows), forecast length (five to seven days) and graph length (24 to 48 hours). The New York previews use six rows, seven days and 24 hours with dew point enabled. The summary under the graph shows the first stretch of hours with at least a 50% precipitation chance and its peak probability. If the forecast ends during that stretch, the display omits the end time. Otherwise, when no stretch qualifies, look for strong gusts, a temperature change or the peak precipitation chance.

- **2-bit anti-aliased type and weather icons:** Bitter text (with dark, legible small labels) and precomputed 2-bit weather, alert and error icons (`32`, `48`, `64` and `196` px) with smooth edges and evenly filled clouds across all sky states.
- **Four-greyscale widgets and shading:** dedicated multi-tone widget icons at both 5- and 6-row sizes (including pollen, visibility, humidity, dew point, air quality, indoor pair, heat stress and barometer), a moon shaded from NASA's lunar map, contrast-coded precipitation bars, rounded alternating forecast cards, rounded nighttime shading behind the graph, and 4-level anti-aliased temperature and dew point curves with high/low peak callouts.
- **Two pages:** **Now** (left) and **Forecast** (right), which shows weather.gov's forecast in words across six periods in two columns of rounded day and night cards, toggled with a button (`KEY2` on the TRMNL kit, the left button on the E1001). It renders from the weather saved on the last update without WiFi and returns to Now five minutes after the last press. The text comes from weather.gov only, so other forecast sources say so.

A refresh takes about 4 seconds. The greys were measured on the panel: black, dark grey, light grey and white come out at L\* 19, 34, 67 and 100.

### 7.5" black and white (1-bit)

<img src="showcase/preview-75-bw.png" width="80%" />

The classic 800×480 layout in 1-bit line art. Used on the DIY FireBeetle 2 ESP32-E build (`dfrobot_firebeetle2_esp32e`, where 4 MB flash and no PSRAM rule out the four-grey build), and available as an optional 1-bit build on the reTerminal E1001 (`seeed_reterminal_e1001`), the TRMNL kit (`seeed_xiao_ee04`), and the EE05 (`seeed_xiao_ee05_classic`).

### 7.5" three-colour (black/white/red)

<img src="showcase/preview-75-3c.png" width="80%" />

For the FireBeetle 2 ESP32-E with a 7.5" (B) panel, set `PLATFORMIO_BUILD_FLAGS="-D DISP_3C_B"` when building `dfrobot_firebeetle2_esp32e`. The default FireBeetle build still targets the monochrome panel. The three-colour dashboard uses red for temperature and warnings, a dashed black dew point curve and patterned precipitation bars. A full refresh takes about 12 seconds.

### 7.3" full colour (reTerminal E1002)

<img src="showcase/preview-e1002.png" width="80%" />

On the seven-colour and Spectra 6 panels the same layout uses full-colour weather and widget icons. The icons are drawn from the [InkyPi](https://github.com/fatihak/InkyPi) set and reduced to the panel's inks. Highs are red and lows blue, the dew point is a blue curve, and UV, air quality and pollen sit on colour-coded chips. A full refresh takes about 28 seconds. Its white reflects about 40 % as much light as paper, against about 70 % for a black-and-white panel, so next to one it looks greyer than the preview. A dark mode (white on black) is also available.

For Hebrew, choose it under **Language** on the settings page. [See the Netanya afternoon simulation](showcase/preview-e1002-he.png).

### 7.09" high-resolution colour (XIAO EE02)

The 3C editorial design is the default landscape layout on `seeed_xiao_ee02_709`. The outlook above the hourly graph uses the same weather data as the graph.

<table>
  <tr>
    <td width="50%" align="center"><img src="showcase/preview-gdeb0709e01.png" width="400" alt="7.09&quot; — light mode" /></td>
    <td width="50%" align="center"><img src="showcase/preview-gdeb0709e01-dark.png" width="400" alt="7.09&quot; — dark mode" /></td>
  </tr>
  <tr>
    <td align="center">Light mode</td>
    <td align="center">Dark mode</td>
  </tr>
</table>

Good Display's GDEB0709E01 has four times the dots of the 7.3" panels (1600×1200, 282 ppi), so it has a layout of its own:

- **Top sky band:** adapts across 14 day and night weather moods behind the hero conditions, the sun's path through the day with sunrise and sunset (or tomorrow's arc and countdown at night), the moon at its true phase from NASA's LRO lunar map, city/date, and inlaid weather alerts (up to three cards, with overflow summarised when space runs out).
- **Bottom-left:** the next 24 to 48 hours as an editorial matrix of 8 columns, or 12 in portrait (`graph_columns`) — native `54 px` weather icons, a dynamically scaled temperature graph with a neutral silver ribbon between temperature and dew point or feels-like (`graph_curve`), cloud-cover ceiling bars, rain probability capsules and precipitation amounts, and wind direction, speed, and gusts (red at `30 mph+`) — above a 4×2 readings grid chosen in the portal (`panel_slots`).
- **Bottom-right:** the 7-day breakdown with native `78 px` icons, aligned lows and highs, range bars coloured by temperature (navy at 0 °F, blue at freezing, green in the 50s, yellow at 70 °F, red at 90 °F, so a cold week looks cold) with a dot at the temperature now, precipitation chance/totals, and a right-aligned status footer.

The layout keeps colour to flat areas, and its colours were measured from test cards scanned on a flatbed: the panel's black is a true black, its blue a royal blue and its white a cool white that reflects about half as much light as paper. A refresh takes about 30 seconds for a mostly white page and up to 50 for one with a lot of colour. English only so far.

### 4.26" four greys (XIAO EE05)

<table>
  <tr>
    <th width="33%">Home (four greys)</th>
    <th width="33%">Hours (black and white)</th>
    <th width="33%">Week (black and white)</th>
  </tr>
  <tr>
    <td width="33%" align="center"><img src="showcase/preview-ee05-426-home.png" width="280" alt="4.26&quot; four greys — Home page" /></td>
    <td width="33%" align="center"><img src="showcase/preview-ee05-426-hours.png" width="280" alt="4.26&quot; — Hours page" /></td>
    <td width="33%" align="center"><img src="showcase/preview-ee05-426-week.png" width="280" alt="4.26&quot; — Week page" /></td>
  </tr>
</table>

Seeed's 4.26" panel (219 ppi) is black and white with a waveform for four greys. Its layout comes in pages:

- **Home**, drawn in the four greys on every scheduled update (a full refresh of about 4 s):
  - the current conditions;
  - three tiles chosen in the portal (`home_tiles`), each a title over its reading: wind with gusts; indoor temperature with its trend arrow; air quality; the moon, from NASA's map, lit for its real phase; and others;
  - the next 24 hours as a graph, with the chance of rain on its own 0–100 % scale;
  - five days.
- **Hours** and **Week**, turned to with **KEY3** and drawn in black and white in about 2 s from the weather the last update saved, without the network:
  - Hours: every hour of the next 24, with sky, temperature, feels like, rain chance and wind.
  - Week: seven days with rain, wind and each day's range against the week's.

  The home page comes back five minutes after the last press.

The greys were measured on the panel. Black, dark grey, light grey and white come out at L\* 16, 69, 81 and 100, so the layout also uses checkers of two levels, which at this density read as tones of their own. Supports English, Hebrew (`he_IL`, right-to-left) and the other compiled-in locales.

### 4.26" layout in colour (reTerminal E1002)

<img src="showcase/preview-e1002-426c.png" width="80%" />

The 4.26" layout's home page also runs on the E1002's 7.3" Spectra 6 (`seeed_reterminal_e1002_426c`), in the panel's colours:

- highs and the temperature line in red, lows and the dew point in blue, and the outdoor humidity after a blue drop;
- colour weather icons, made by the 7.09" layout's recipe;
- tiles outlined on white, as dots of grey break up the small text on them; air quality and pollen get a band of the EPA's colour behind their level;
- a full day name over each forecast day;
- alerts in a band under the header, in the warning's own colour where it names one (the Israel Meteorological Service's yellow, orange and red), red otherwise.

It keeps to the home page: a refresh takes about 28 seconds, too long for pages turned by hand. In Hebrew it is mirrored right to left.

## Building and flashing

**The easy way:** the [installer page](https://aryeh95.github.io/weathergov-epd/install/) puts a released version on a new board over USB, from Chrome, Edge or Firefox on a computer. Choose the board, connect it, install, and carry on with [the setup from your phone](#setup-from-your-phone). Nothing to compile. The rest of this section is for building it yourself.

Open the installer for your board · [EE04](https://aryeh95.github.io/weathergov-epd/install/?board=ee04) · [EE05](https://aryeh95.github.io/weathergov-epd/install/?board=ee05) · [EE02](https://aryeh95.github.io/weathergov-epd/install/?board=ee02) · [E1001](https://aryeh95.github.io/weathergov-epd/install/?board=e1001) · [E1002](https://aryeh95.github.io/weathergov-epd/install/?board=e1002) · [FireBeetle](https://aryeh95.github.io/weathergov-epd/install/?board=firebeetle)

The firmware is built with [PlatformIO](https://platformio.org/): either the [VS Code extension](https://platformio.org/install/ide?install=vscode) or the command line (`pip install platformio`). Clone or download this repository and open the `platformio` folder.

### Build targets

Each target selects its board, panel, sensor and pins by itself. Only the DIY build needs [compile-time settings](#compile-time-settings) for its panel.

| Target | Hardware |
|---|---|
| `dfrobot_firebeetle2_esp32e` | FireBeetle 2 ESP32-E (USB-C) with a 7.5" panel on a DESPI-C02, or a 7.3" colour panel on a DESPI-C73. The default target; select the panel in config.h. |
| `firebeetle32` | The older micro-USB FireBeetle ESP32. Change `PIN_BAT_ADC` to `A0` and `PIN_EPD_BUSY` to `5` in config.cpp. |
| `seeed_reterminal_e1002` | reTerminal E1002 |
| `seeed_reterminal_e1002_426c`, `seeed_reterminal_e1002_426c_he` | reTerminal E1002 running the 4.26" layout's home page in Spectra 6 colour (English or Hebrew) |
| `seeed_reterminal_e1001_grey` | reTerminal E1001 in four greys, with the forecast page |
| `seeed_reterminal_e1001` | reTerminal E1001, 1-bit black and white |
| `seeed_xiao_ee04_grey` | TRMNL 7.5" (OG) DIY kit (XIAO EE04) in four greys, with the forecast page |
| `seeed_xiao_ee04` | TRMNL kit, 1-bit black and white |
| `seeed_xiao_ee02_709` | XIAO EE02 with the GDEB0709E01 |
| `seeed_xiao_ee05` | XIAO EE05 with the 4.26" panel (four-grey layout with pages) |
| `seeed_xiao_ee05_classic` | XIAO EE05 drawing the 7.5" black-and-white layout instead |
| `seeed_reterminal_e1002_testcard`, `seeed_xiao_ee02_709_testcard`, `seeed_xiao_ee05_testcard`, `seeed_xiao_ee04_grey_testcard` | A test card instead of the weather (inks, greys, type sizes, orientation marks); no WiFi needed. Useful to check a new panel first. |

### Compile-time settings

WiFi, location, time zone, formats, schedule, battery thresholds, weather sources, API keys, fonts and the widget layout are all **runtime settings**. They live in `config.json` and the portal, and need no rebuild ([reference](#configuration-reference-configjson)). Everything in `platformio/src/config.cpp` except the pin assignments has a `config.json` key, so config.cpp only provides the defaults.

What is **compiled in**, and so needs a rebuild to change, is in [`platformio/include/config.h`](platformio/include/config.h):

| Setting | Default | Options and notes |
|---|---|---|
| Panel: `DISP_BW_V2`, `DISP_3C_B`, `DISP_7C_F`, `DISP_7C_E6`, `DISP_BW_V1` | `DISP_BW_V2` | DIY build only; the Seeed targets set their own. |
| Driver board: `DRIVER_DESPI_C02`, `DRIVER_WAVESHARE` | `DRIVER_DESPI_C02` | Keep `DRIVER_DESPI_C02` for a DESPI-C73 too: the setting only sets the length of the reset pulse. Waveshare's HATs (rev 2.2/2.3) are deprecated. |
| Indoor sensor: `SENSOR_AUTO`, `SENSOR_BME280`, `SENSOR_BME680`, `SENSOR_SHT4X`, `SENSOR_NONE` | `SENSOR_AUTO`: finds which of the three is wired, or none | DIY build only; the Seeed targets set their own. `SENSOR_INIT_DELAY_MS 300` if the BME280 reads nothing. |
| `LOCALE` | `en_US` | `de_DE`, `en_GB`, `es_ES`, `et_EE`, `fi_FI`, `fr_FR`, `he_IL`, `it_IT`, `nl_BE`, `pl_PL`, `pt_BR`. The language a device starts in. The E1001, E1002, EE04 and EE05 carry all of them, and **Language** on the settings page switches; the FireBeetle (4 MB) and the 7.09" panel carry only this one. A locale can bring its own unit and font defaults (`include/locales/locale_<code>.defaults.h`). |
| Temperature: `UNITS_TEMP_FAHRENHEIT`, `_CELSIUS`, `_KELVIN` | Fahrenheit | This and the next four set what a device starts with. **Units** on the settings page changes them without a new build. |
| Wind: `UNITS_SPEED_MILESPERHOUR`, `_KILOMETERSPERHOUR`, `_METERSPERSECOND`, `_FEETPERSECOND`, `_KNOTS`, `_BEAUFORT` | mph | |
| Pressure: `UNITS_PRES_MILLIBARS`, `_HECTOPASCALS`, `_INCHESOFMERCURY`, `_MILLIMETERSOFMERCURY`, `_PASCALS`, `_ATMOSPHERES`, … | mbar | |
| Visibility: `UNITS_DIST_MILES`, `_KILOMETERS` | miles | |
| Daily precipitation: `UNITS_DAILY_PRECIP_INCHES`, `_MILLIMETERS`, `_CENTIMETERS`, `_POP` | inches | Amounts come from weather.gov's gridpoint forecast for about 3 days, then Open-Meteo. On snow days it is weather.gov's new snowfall, not melted water; where there is none, or the day mixes rain and snow, the chance is shown. `_POP` shows the chance instead (and saves one large request per update). |
| Fonts: `FONT_INCLUDE_<Family> 1` | Lodestar B+ on FireBeetle, optional on Seeed boards | The portal lists compiled families that support your language. Add a TTF with `tools/fontconvert.py` and `tools/gen_font_table.py`. |
| `ACCENT_COLOR` | `GxEPD_RED` | The three-colour panel's accent. |
| `COLOR_SUN`, `COLOR_PRECIP`, `COLOR_TEMP_HI`, … | yellow, blue, red, … | The full-colour panels' palette, by meaning. |
| `WIND_INDICATOR_*`, `WIND_ICONS_*` | arrow, 16 directions | Arrow, degrees or compass points; the arrow's precision. |
| `TEMP_ORDER_HL` / `TEMP_ORDER_LH` | high first | |
| `DISPLAY_DAILY_PRECIP` | `2` (only when forecast) | `0` never, `1` always. |
| `DISPLAY_HOURLY_ICONS`, `DISPLAY_ALERTS` | `1` | `0` hides them. |
| `STATUS_BAR_EXTRAS_*` | battery %, WiFi strength | Battery voltage and RSSI can be added. |
| `BATTERY_MONITORING` | `1` | `0` for a display without a battery. |
| `EPD709_ROTATION` | `1` | GDEB0709E01 only: `3` if the picture is upside down. |
| `DEBUG_LEVEL` | `0` | `1` more serial output, `2` also the API replies. |
| `SIMULATE_OUTAGE`, `FORCE_PORTAL` | off | For testing only. |

Ways to set them:

- **Edit config.h**.
- **Pass them on the command line, which leaves the file alone:**

  ```
  PLATFORMIO_BUILD_FLAGS="-D LOCALE=he_IL" pio run -e seeed_reterminal_e1002
  PLATFORMIO_BUILD_FLAGS="-D DISP_3C_B -D SENSOR_SHT4X" pio run
  ```

  With `-D LOCALE=he_IL`, Hebrew's defaults file switches to metric units, Israel's time zone and the Heebo font.
- **Pins:** set them in `platformio/src/config.cpp`. Only the DIY build has a choice; the defaults match the wiring diagram, and the Seeed boards' pins are fixed.
- **Certificates:** the servers' certificates are checked against the root CAs in `cert.h`, valid until 2035. To build without verification, create `platformio/include/config_local.h` containing `#define USE_HTTPS_NO_CERT_VERIF`. Git ignores that file.

### Flashing over USB

```
pio run -e <target> -t upload             # build and flash the firmware
pio run -e <target> -t upload --upload-port COM5   # if more than one port is attached
pio run -e <target> -t uploadfs           # optional: write data/config.json to the device
```

In VS Code, pick the target in the status bar and use **PlatformIO: Upload**.

A freshly flashed device needs no filesystem upload. It formats its storage, finds no WiFi settings and opens the setup hotspot ([Setup from your phone](#setup-from-your-phone)). `uploadfs` is only for preloading a prepared `data/config.json`, and it replaces the one on the device.

Notes per board:

- **FireBeetle 2 ESP32-E:** if the upload stops with `Wrong boot mode detected (0x13)`, unplug the board, connect GPIO0 (labelled 0/D5) to GND, and plug it back in. Other upload errors usually mean a missing USB-serial driver.
- **reTerminal E1001 / E1002:** they flash through their own USB-serial chip (a CH340). If the upload cannot connect while the display sleeps, press the reset button and try again.
- **XIAO EE02 / EE04 / EE05:** the USB port is the ESP32-S3's own, and serial output appears there. While a computer is attached, the board waits awake between updates instead of sleeping, so it can be flashed and its log read at any time. If no port appears (the board was asleep), press RST once. Some power banks switch themselves off at the tiny current the board draws asleep. The EE04 restarts by itself after an upload; no button is needed.
- **Test cards:** flash a test card target before the weather on a new panel. It shows the inks or greys, a ladder of type sizes and named corners, so one look tells you whether the picture is the right way up.

### Updates over WiFi

Open **Device tools → Firmware update** on the display's setup page. For a device with an older portal, install a matching firmware file manually once to add online updates. First-time installation still requires a compatible partition table and bootloader.

1. Choose **Stable**, **Beta** or **Development** and tap **Check for updates**. Only published releases matching your board, panel and layout appear; one image carries every language. An empty channel has no downloads yet.
2. Review the version and release notes. Tap **Download & install** and confirm. Unsaved settings changes are saved first, and one restart applies both. Your browser needs internet access and a connection to the display. Keep the page open until the device confirms the update.
3. The browser transfers the image over the local network. The ESP32 verifies the release signature before activating the image. After restart, reopen setup to confirm the installed version.

Once a day, a released firmware also looks for a newer version by itself, during an update it makes anyway. If there is one, the status bar says **New version** in place of "Updated", and the page above names it. It only looks: nothing is downloaded or installed until you do it. A display on a stable release is told only about stable ones; one on a beta or development release also about those at least as stable. Turn it off with **Daily look for a new version** in the portal (`update_check` in config.json). Firmware you compile yourself never looks.

The [release guide](tools/release/README.md) lists all supported profiles. Published 7.5″ Seeed builds use four grey levels. FireBeetle 2 supports monochrome and black/white/red.

**Manual upload** remains available for recovery and local builds. Choose a trusted matching application binary from [GitHub Releases](https://github.com/Aryeh95/weathergov-epd/releases) or build with `pio run -e <target>` and select `.pio/build/<target>/firmware.bin`. Tap **Upload & Install**. The manual path checks the board and panel but does not verify a release signature.

The new image goes into a spare flash slot and takes effect only once it has been received and verified, so an interrupted upload leaves the running firmware alone. Every build records its target and panel, and the portal refuses a file built for another board or panel unless you tick **Install even if...**. The settings page is part of the firmware, so an update brings its own page and leaves the device's `config.json` as it is.

## Setup from your phone

A device without WiFi settings starts its own hotspot and shows how to reach it on the panel:

<table>
  <tr>
    <td width="50%" align="center"><img src="showcase/setup-screen.png" width="400" alt="The panel in setup mode" /></td>
    <td width="50%" align="center"><img src="showcase/portal-setup.png" width="300" alt="The WiFi setup page" /></td>
  </tr>
  <tr>
    <td align="center">The panel in setup mode</td>
    <td align="center">The setup page on a phone</td>
  </tr>
</table>

1. On your phone, join **`WeatherEPD-Setup`** (password **`weatherepd`**).
2. The setup page should open by itself. If it doesn't, browse to **http://192.168.4.1/**.
3. Swipe the row of sections on a phone to find each setting. Fill in the page:
   - **WiFi:** tap **Scan** to list networks, strongest first. 2.4 GHz only.
   - **Location:** tap **Detect my location**, or enter latitude and longitude.
   - **Time zone and formats:** dropdowns with live examples.
   - The rest (schedule, forecast days, widgets, API keys) can be set now or later.
4. Tap **Save & Restart**. The weather appears within a minute or two.

If setup isn't finished within 10 minutes, the device shows "Setup paused" and sleeps to save the battery; press reset to start again.

**Opening the portal later.** Once configured, the portal is reachable at `http://weatherepd.local/` or the device's IP for 10 minutes (adjustable) after you open it:

| Device | Open the portal | Refresh now | Other buttons |
|---|---|---|---|
| FireBeetle DIY build | Press RST **twice**, one to three seconds apart, after the panel has finished refreshing | RST once | |
| reTerminal E1001 / E1002 | Middle button | Green (right) button | Left button turns the page (E1001 grey build) |
| XIAO EE02 | KEY1 | KEY2 | KEY3 unused |
| XIAO EE04 (TRMNL kit) | KEY0 | KEY1 | KEY2 turns the page (grey build) |
| XIAO EE05 | KEY1 | KEY2 | KEY3 turns the page; RST restarts |

What the portal offers:

- **Every setting**, in a form:
  - **WiFi** with a scan, and an optional static IP.
  - **Location** with phone GPS.
  - **Time & schedule** for time zone, clock style, dates, refresh interval, active hours, WiFi retries and offline behaviour. Hebrew builds also show Shabbat and holiday settings.
  - **Display** for language, units (temperature, wind, pressure, distance and precipitation), graph length, forecast days, fonts, theme and refresh options where supported. The 7.09" panel has orientation and temperature curve settings.
  - **Weather sources** for the weather.gov contact, AirNow and Google keys, local relay and data providers.
  - **Widgets** for five or six rows of readings. Selecting a widget already in use swaps the two positions. The 7.09" panel has eight readings and the tile layout has three home tiles. To select **Pollen**, enter a Google key with the Pollen API enabled under **Weather sources**. Removing the key keeps your widget placement.

The page loads the device's saved settings. The browser draws an approximate preview with available fonts. It uses the weather, alerts and readings the device last showed, and says when they are from. Before the first forecast, it draws sample weather. A new location or source shows after you save. Tap the preview to enlarge it. Changes stay in the browser until **Save & Restart**. **Discard** returns to the settings loaded when the page opened. With no pending changes, **Exit & restart** resumes normal operation without writing the settings. The countdown estimates the time left since the last device request. Editing locally does not reset it.

**Device tools** includes the following options.

- **Backup & Restore:** download the settings as a JSON file, or restore a saved one.
- **A raw JSON editor** for the rest (battery thresholds, NTP servers, portal options). Saves are checked on the device and keep a backup (`config.bak`).
- **Diagnostics:** what the display did on its last wake and on the last one that failed: the result, how long WiFi, the weather requests and the screen took, the battery voltage and the WiFi signal. It also counts the screen's refreshes and the ones that failed (the panel never started, or never finished), with a button to start again from zero, after changing a panel for example. Sleep, a flat battery and updates keep the count; erasing the board clears it. The panel cannot report a picture that came out wrong, so that is not counted as a failure.
- **Firmware update** ([above](#updates-over-wifi)). When the display has found a newer release, an **Update available** button at the top of every page leads here. The progress bar tracks the transfer. At 100%, wait for the device to confirm the update before closing the portal.

<table>
  <tr>
    <td width="33%" align="center"><img src="showcase/portal-schedule.png" width="260" alt="Portal display settings and live preview" /></td>
    <td width="33%" align="center"><img src="showcase/portal-widgets.png" width="260" alt="Portal: widget slots" /></td>
    <td width="33%" align="center"><img src="showcase/portal-update-diag.png" width="260" alt="Portal device tools and diagnostics" /></td>
  </tr>
  <tr>
    <td align="center">Display and live preview</td>
    <td align="center">Widget slots</td>
    <td align="center">Device tools and diagnostics</td>
  </tr>
</table>

Try the page locally with `python tools/portal_preview.py --board=ee04`. It serves the firmware page with simulated device responses and discards saves. Run `node tools/portal_test.cjs` from the repository root with Python, Playwright Core (`playwright-core`) and Chrome, Chromium or Edge installed to check mobile and desktop settings flows.

## Configuration reference (config.json)

All runtime settings live in [`platformio/data/config.json`](platformio/data/config.json) on the device, with `//` comments explaining every option. You can change them three ways:

- in the portal;
- by editing the file and running `pio run -t uploadfs`;
- by deleting a key, which falls back to the default compiled into `config.cpp`.

<details>
<summary><b>Weather sources and API keys</b></summary>

- `api.forecast_source`: where the forecasts, condition icons and alerts come from.
  - `"nws"` (the default) is weather.gov, US only.
  - `"open-meteo"` is worldwide and keyless, with a 7-day forecast, hourly temperature, humidity, rain chance, wind and condition codes, and daily rain totals. It has no alerts.
  - `"ims"` is the Israel Meteorological Service: hourly forecasts and regional warnings, Israel only. Replies follow the display's language. `api.ims_location_id` picks one of IMS's ~160 locations ([list](https://ims.gov.il/en/locations_info)); `0` takes the nearest. IMS times are Israel time, so set `timezone` to match. The default in a Hebrew build.

  A source that doesn't cover your coordinates is replaced when the settings load: weather.gov outside the US and its territories, IMS outside Israel. The display then uses the one that does cover them, or Open-Meteo. The portal offers each one only for coordinates it covers, and says so when it switches. AirNow and the Ministry's air quality follow the same rule (`aqi_source` goes back to `"auto"`).
- `api.current_source`: where the current conditions come from.
  - `"open-meteo"` (default) is Open-Meteo's model at your coordinates, updated about every 15 minutes.
  - `"google"` is the [Google Weather API](https://developers.google.com/maps/documentation/weather)'s station-blended nowcast, using `pollen_api_key`.
  - `"nws"` is the forecast source's own: weather.gov's forecast for the current hour, or IMS's current conditions. Pressure and visibility then come from Open-Meteo.

  If the source fails, the display falls back to the hourly forecast and the last cached values.
- `api.aqi_source`: where the air quality index comes from.
  - `"auto"` (default): Israel's Ministry of Environmental Protection with IMS, else AirNow when its key is set, else Open-Meteo's model.
  - `"airnow"`, `"israel"` or `"model"` force one.

  The Israeli index is the worst current value among stations within 15 km; `api.il_aq_station_id` pins a single station.
- `api.nws_user_agent`: weather.gov asks for a contact email in the User-Agent, so they can reach you if your device misbehaves. Please set one.
- `api.airnow_api_key`: optional. A free [AirNow key](https://docs.airnowapi.org/) gives the EPA's official measured US AQI.
- `api.pollen_api_key`: optional. A Google Maps Platform key with the Pollen API enabled turns on the pollen widget. The same key serves `current_source: "google"` when the Weather API is enabled on its project.
- `api.local_relay`: optional, ex. `"192.168.1.50:8080"`. The address of a [weather relay](tools/relay/README.md) on your home network, which fetches everything ahead of time so each wake takes about a second of WiFi instead of 10-20. When the relay doesn't answer, the display fetches directly.

</details>

<details>
<summary><b>What the display shows</b></summary>

- `widget_positions`: the 800×480 layouts' 14 widgets: sunrise, sunset, humidity, dewpoint, heat_stress, wind, uvi, pressure, air_quality, visibility, moon_phase, pollen, intemp, inhumidity. Each gets a slot number (0, 1 in the top row, 2, 3 in the next…), or `-1` to hide it.
- `widget_rows`: `5` (10 slots) or `6` (12 slots).
- `forecast_days`: 5 to 7 days in the forecast row.
- `sleep.hourly_graph_max`: hours on the graph, 8 to 48.
- `graph_dewpoint`: adds the dew point as a second curve on the graph.
- `font` and `font_small` select the main and small text families under **Display → Appearance**. Leave the small setting empty to follow the main one. Select **Lodestar B+** (`"LodestarPlus"` in JSON) for wider word spacing and a distinct numeral 1. The 7.5″ four-gray layout smooths the edges and uses hand-drawn degree signs at small sizes. The browser approximates the font with locally available faces.
  - Seeed boards retain their existing defaults. The 7.09″ and 4.26″ layouts offer Bitter and Lodestar B+. The standard 800×480 layouts also offer FreeSans.
  - FireBeetle builds use Lodestar B+ as their only Latin-1 family. Saved FreeSans and Bitter choices fall back to it. The 5 pt monochrome bitmap uses the original FreeSans face for legibility.
  - Hebrew stays on Heebo and Polish on Lato CE.
- `dark_mode`: white on black, on the colour panels.
- `panel_slots` (7.09" layout): its eight readings.
- `graph_curve` (7.09" layout): `"dew"` (default, temperature and dew point), `"feels"` (temperature and feels like), or `"none"` (temperature only). weather.gov gives rain amounts only as 6-hour totals; each hour gets a share of its total by its chance of rain. Snow hours show new snow instead, marked with a flake, and mixed hours a dash.
- `graph_columns` (7.09" portrait): `12` (default, every second hour of 24) or `8` (every third, with wider columns). Landscape always has 8.
- `graph_dots` (7.09"): `true` puts a dot on the graph's lines at each column. Off by default.
- `fast_refresh` (7.09"): `true` draws the weather page in about 15 s at 17-21 °C and 17.5 s at 21-25.5 °C (the stock refresh takes 30-49 s), with the same colours: the device reads the panel's own stored waveform and temperature and builds a shorter one from it. Outside that range, or if anything does not check out, it raises the controllers' clock instead (about 20 s). Every 10th update is a normal one. The faster waveform follows the [E-paper LUT research](https://github.com/jonasniesner/epaper-lut-research) by Jonas Niesner. Tested overnight on one panel: experimental, off by default.
- `fast_refresh` (reTerminal E1002): `true` draws the weather page in about 18 s instead of 28 at room temperature (37 s instead of 46 below about 19 °C): the device reads the waveform the panel loaded for its temperature and leaves out its two shaking stages, keeping the colour stages and the charge balance. If the waveform is not shaped as expected it refreshes normally. Every 10th update is a normal one. Tested for 24 hours on one panel: off by default.
- `fast_refresh` (4.26" on the XIAO EE05): `true` changes the screen in about 1.5 s without flashing, with every page in greys. Only the pixels that change are driven, along with the light grey areas and what lies beside a change. The first page after a restart or the refresh key, and every 11th update, cleans the panel with a flashing refresh of about 10 s. Tested on one panel at room temperature, for up to nine page turns in a row: experimental, off by default.
- `fast_refresh` (7.5" black and white in four greys): `true` updates the weather in about 2 s without flashing; the hourly graph fades to white and comes back. Only what changes is driven, and the pixels beside it. Another page, another weather icon and every 10th update are drawn with the clean refresh, which flashes. Tested on one panel at room temperature: experimental, off by default.
- `home_tiles` (4.26" layout): its three home tiles, from wind, air_quality, indoor, intemp, inhumidity, humidity, dewpoint, heat_stress, pressure, uvi, pollen, visibility, sun and moon_phase.
- `time.time_format`, `hour_format`, `date_format`, `refresh_time_format`: strftime formats, with dropdowns in the portal. `%K` / `%J` add the Hebrew calendar date, and `%Q` the holiday's name on the day.
- `heat_stress` widget: the Israel Meteorological Service's discomfort index, with its level on a colour chip. Hidden by default, except in a Hebrew build, where it takes the dew point's slot.

</details>

<details>
<summary><b>Schedule, power and network</b></summary>

- `sleep.sleep_duration_minutes`: time between updates (default 15).
- `sleep.bed_time_hour`, `sleep.wake_time_hour`: no updates between these hours (default midnight to 5 am).
- `sleep.wifi_retry_interval_minutes`: how soon to retry after a failed connection (default 15).
- `sleep.outage_grace_minutes`: how long the last weather stays on screen, marked as old, before an error screen replaces it. The default `-1` keeps it for as long as the outage lasts, with the error in the status bar; `0` shows errors at once. Only timer wakes hold the screen; after a button press or reset an error is shown straight away.
- `update_check`: `false` stops the daily look for a newer release (default `true`).
- `battery.*`: the low-battery thresholds, in millivolts (warn 3535, low 3462, very low 3442, critical 3404), and the sleep intervals while low (30 and 120 minutes).
- `wifi.static_ip`, `gateway`, `subnet`, `dns`: a static address skips DHCP, saving 2–4 s per wake. It is used only on the network it was set for (`wifi.static_ssid`, which the portal fills in); on any other network the display uses DHCP, and choosing another network in the portal clears the static address.
- `wifi.timeout_ms`, `time.ntp_server_1`/`_2`, `time.ntp_timeout_ms`, `api.http_client_tcp_timeout_ms`: network timeouts and time servers.
- `portal.ap_password`, `portal.timeout_minutes`: the setup hotspot's password, and how long the portal stays open.

</details>

<details>
<summary><b>Languages: Hebrew, Polish and the rest</b></summary>

- **Choosing the language:** **Language** on the settings page (`"language"` in `config.json`) on the E1001, E1002, EE04 and EE05. Units, clock and date style follow it unless you changed them. On the FireBeetle and the 7.09" panel, set `LOCALE` at build time ([compile-time settings](#compile-time-settings)); the 7.09" layout is worded in English. Each locale can bring its own defaults: units, time zone and font.
- **Hebrew (`he_IL`):**
  - It switches on the Heebo family, and lays each line out right to left, numbers and Latin words keeping their order.
  - The forecast row runs right to left, with day names spelt out where they fit. Units use the Israeli abbreviations.
  - With IMS as the source, the current conditions get a short description, and IMS's warnings are shown as IMS words them.
  - The setup portal comes up in Hebrew too ([screenshot](showcase/portal-he.png)).
  - Previews: [Netanya](showcase/preview-netanya-he.png), [an alert](showcase/preview-netanya-he-alert.png).
- **Shabbat and holidays:**
  - On Friday and on the eve of a holiday, the sunset widget shows candle lighting (sunset less `shabbat.candle_lighting_minutes`, default 18).
  - On Shabbat and holidays it shows when they end (sunset plus `shabbat.havdalah_minutes`, default 42).
  - Holidays follow the Israeli calendar. `shabbat.show` forces it on or off; a Hebrew build has it on.
  - Previews: [Friday](showcase/preview-netanya-he-friday.png), [Shabbat](showcase/preview-netanya-he-shabbat.png).
- **Polish (`pl_PL`):** it draws through a Latin-2 font family (Lato CE), so every Polish letter shows, and it switches to metric units. Use Open-Meteo as the forecast source. Previews: [Kraków](showcase/preview-krakow-pl.png), [afternoon](showcase/preview-krakow-pl-afternoon.png).

</details>

## Assembly

### DIY: FireBeetle ESP32 and a 7.5" or 7.3" panel

<p float="left">
  <img src="showcase/assembled-demo-raleigh-side.jpg" width="49%" />
  <img src="showcase/assembled-demo-raleigh-back.jpg" width="49%" />
</p>

**Parts** (the DFRobot links are the upstream author's affiliate links, the sensor links are this project's; see the [disclosure](#supported-hardware)):

| Part | Notes |
|---|---|
| [FireBeetle 2 ESP32-E](https://www.dfrobot.com/product-2195.html?tracking=PfSxQ8) | Low-power board with USB-C and battery charging. A [version with headers](https://www.dfrobot.com/product-2231.html?tracking=PfSxQ8) allows a solder-free build. |
| An e-paper panel | See [Supported hardware](#supported-hardware). Waveshare and Good Display panels are equivalent. |
| Adapter: [DESPI-C02](https://www.aliexpress.us/item/3256804446769469.html) for a 7.5" panel, DESPI-C73 for a 7.3" colour panel | The 7.5" panels have a 24-pin ribbon. The 7.3" colour panels have a 50-pin one, which only the DESPI-C73 takes. Waveshare's HATs (rev 2.2/2.3) are not recommended. |
| Indoor sensor (optional): [BME280](https://s.click.aliexpress.com/e/_c3tnfFRw), BME680 or [SHT40/41/45](https://s.click.aliexpress.com/e/_c4MfhsCC) | Temperature and humidity. The firmware finds out which one is wired. On the BME280 page, choose the model with a single hole, labelled 5V; it is still wired to the 3V3 pin. On the SHT page, choose SHT40, SHT41 or SHT45; the SHT30, SHT31 and SHT35 do not work. Buy one with headers for a solder-free build. |
| 3.7 V LiPo with a JST-PH 2.0 plug | Any capacity; 5000 mAh lasts about 6–12 months at a 30-minute interval. |
| Wires, a soldering iron, optionally a reset button for the enclosure | |

**Wiring:**

![Wiring diagram with the DESPI-C02 driver board](showcase/wiring_diagram_despi-c02.png)

The DESPI-C02 and the DESPI-C73 have the same eight header pins, and the three sensors the same four, so the diagram holds for all of them:

| DESPI-C02 or DESPI-C73 | FireBeetle 2 ESP32-E |
|---|---|
| BUSY | 14 |
| RES | 21 |
| D/C | 22 |
| CS | 13 |
| SCK | 18 |
| SDI | 23 |
| GND | GND |
| 3.3V | 3V3 |

| BME280, BME680 or SHT4x | FireBeetle 2 ESP32-E |
|---|---|
| VIN | 4 (powers the sensor only while it's read) |
| GND | GND |
| SCL | 16 |
| SDA | 17 |

- **Adapter switch:** set the DESPI-C02's RESE switch to **0.47**. The DESPI-C73 has none. For a Waveshare HAT, set Display Config to **B** and Interface Config to **0**. Rev 2.3 has an extra PWR pin, which goes to 3.3 V.
- **The DESPI-C73's ribbon connector:** lift its black lever before sliding the panel's 50-pin ribbon in, then press the lever down firmly. A ribbon that isn't fully seated can leave the panel blank.
- **Battery polarity:** JST-PH 2.0 plugs aren't standardised, so check yours, and swap the wires in the plug if needed. The battery charges whenever the board has USB-C power.
- **Low-power pad:** for longer battery life, cut the FireBeetle's low-power pad (see [DFRobot's wiki](https://wiki.dfrobot.com/FireBeetle_Board_ESP32_E_SKU_DFR0654)). That saves about 500 µA, and sleep current falls to about 13 µA.
- **Pins:** the diagram's pins are the defaults in `config.cpp`. If you wire differently, change them there.

**Enclosures:** the community has designed many 3D-printed cases for this build:

- [Kingfisher](https://www.printables.com/model/1139047-weather-station-e-ink-frame)
- [Francois Allard](https://www.printables.com/model/791477-weather-station-using-a-esp32)
- [3D Nate](https://www.printables.com/model/661183-e-ink-weather-station-frame)
- [Sven F.](https://www.printables.com/model/657756-case-for-esp32-weather-station)
- [Layers Studio](https://www.printables.com/model/655768-esp32-e-paper-weather-display-stand)
- [PJ Veltri](https://www.printables.com/model/692944-base-and-display-holder-for-esp-32-e-paper-weather)
- [TheMeanCanEHdian](https://www.printables.com/model/841458-weather-display-enclosure)
- [MPHarms](https://www.thingiverse.com/thing:6666148)
- [Plaste-Metz](https://www.printables.com/model/1160924-weather-station-case)
- [kenwch92](https://www.printables.com/model/1505838-over-engineered-display-stand-for-esp32-e-paper-we)
- [Eckerput](https://www.thingiverse.com/thing:7112836)
- [Thomax](https://www.printables.com/model/1363448-esp32-e-paper-weather-display)

Upstream's own case is a wooden stand: 63 mm deep, 49 mm high and 170.2 mm wide (the screen's width), with the screen at 80° and 15 mm from the front. It has a USB extension for charging, a reset button and a magnetic printed bottom cover. A thin acrylic sheet supports the panel.

### Seeed reTerminal E1001 / E1002

No assembly: the panel, battery, buttons, SHT4x sensor and case are built in. Flash `seeed_reterminal_e1002` (or `seeed_reterminal_e1001_grey` for the E1001) and set it up from your phone.

### Seeed XIAO EE02 with the 7.09" panel

> **Known issue:** some 7.09" panels have failed on boards with 47 µF capacitors on the source rails, which the current EE02 uses. Seeed is investigating and working on a new board revision. You may want to wait for it.

- **Parts** ([affiliate links](#supported-hardware)): the [EE02 board](https://www.seeedstudio.com/XIAO-ePaper-Display-Board-ESP32-S3-EE02-p-6639.html?sensecap_affiliate=CriJ13z&referring_service=link) and the [7.09" panel](https://www.seeedstudio.com/7-09-spectratm-6-E-Ink-p-7073.html?sensecap_affiliate=CriJ13z&referring_service=link), or both in the [DIY kit](https://www.seeedstudio.com/XIAO-ePaper-DIY-Kit-7-09inch-Color-ePaper-Display-p-7074.html?sensecap_affiliate=CriJ13z&referring_service=link).
- **Panel:** the GDEB0709E01's 60-pin cable plugs straight into the EE02.
- **Indoor sensor (optional, four wires):** the EE02 has no sensor and no free pins. Without one, the Indoor cell shows visibility, or "No sensor" if visibility already has a cell of its own. An [SHT40, SHT41 or SHT45 breakout](https://s.click.aliexpress.com/e/_c4MfhsCC) (3.3 V, with its own pull-ups; not the SHT30, SHT31 or SHT35 sold on the same page) can be soldered to the pads of **U6**, an empty eight-pad footprint between the buttons and the flash chip. The firmware looks for it on every wake.

  | Sensor | U6 pad | Signal |
  |---|---|---|
  | VIN / 3V3 | 8 | 3.3 V, switched with the panel supply (GPIO43) |
  | SCL | 6 | GPIO11 |
  | SDA | 5 | GPIO13 |
  | GND | 4 | ground |

  - **Finding the pads:** with the USB-C connector at the top right, the footprint's top row is pads 8, 7, 6, 5 from left to right, and its bottom row 1, 2, 3, 4.
  - **Check ground first:** confirm with a meter that pad 4 is ground (the USB connector's shell).
  - **Never 5 V:** the board's pins are 3.3 V.
  - **Placement:** keep the sensor on a few centimetres of wire, away from the board's warmth.
- **Battery:** the reading assumes a 1:2 divider; check it against a meter. With no battery, the charger's green LED blinks, which is normal.
- **Panel care:** Good Display asks for a refresh at least once a day and at least 150 s between refreshes, with no outdoor or direct-sun use.

### Seeed XIAO EE05 with the 4.26" panel

The EE05 fits a 3D-printed case: a remix of Seeed Studio's own enclosure for this kit ([original on GrabCAD](https://grabcad.com/library/opendisplay-4-2_6-in-mono-kit-xiao-en05-epaper-board-4-2_6-in-epaper-display-1)). The remix adds:

- heat-set inserts;
- a vented chamber for an SHT41;
- ribs that hold a 654060 2000 mAh battery;
- a pocket for the antenna;
- a slightly wider screen window;
- button labels engraved in the back.

The STL files and a print guide are on [Printables](https://www.printables.com/model/1881647-e-paper-weather-display).

**Parts** ([affiliate links](#supported-hardware)):

| Qty | Part | Notes |
|---|---|---|
| 1 | [Seeed XIAO ePaper Display Board EE05](https://wiki.seeedstudio.com/epaper_ee05?sensecap_affiliate=CriJ13z&referring_service=link) | Includes the XIAO ESP32-S3 Plus and its FPC antenna. |
| 1 | [Seeed 4.26" monochrome SPI ePaper display](https://www.seeedstudio.com/4-26-Monochrome-SPI-ePaper-Display-p-6398.html?sensecap_affiliate=CriJ13z&referring_service=link) | Comes with the 24-pin FPC adapter and flat cable. |
| 1 | LiPo 654060, 3.7 V, ~2000 mAh, JST-PH 2.0 (optional) | **Check the polarity** against the + mark on the board's BAT connector; many cells are wired the other way. |
| 1 | [SHT40/41/45 breakout](https://s.click.aliexpress.com/e/_c4MfhsCC) with one M2 hole (optional) | Up to about 17 × 13 mm. Not the SHT30, SHT31 or SHT35 sold on the same page. |
| 4 | 28 AWG silicone wire, ~13 cm | For the sensor. |
| 4 + 4 | M3 heat-set inserts (4.4 mm hole) and M3 × 8 screws | Frame corners, through the back cover. |
| 5 + 5 | M2 heat-set inserts (3.4 mm hole) and M2 × 4 screws | The board's four standoffs and the sensor post. |

**Print settings:** PLA or PETG, 0.2 mm layers, 3 walls, 15–20 % infill, no supports. The files are already oriented for the bed. The lid's engraved labels print best with a 0.25 mm nozzle.

**Assembly:**

1. **Inserts:** heat-set the M3 inserts into the frame's corner posts. Heat-set the M2 inserts into the support plate's four board standoffs and its sensor post.
2. **Firmware:** flash `seeed_xiao_ee05` before closing the case.
3. **Panel:** lay the frame face down and drop the panel in, with its ribbon toward the board's display connector.
4. **Support plate:** lay it on the panel. Fold the ribbon gently around its edge into the FPC adapter, and run the 24-pin cable to the board.
5. **Board:** screw the EE05 to the standoffs, components facing away from the panel. Connect and lock the flat cable.
6. **Antenna:** stick the FPC antenna in the pocket inside the back cover. Route its cable through the corner notch to the XIAO's u.FL socket.
7. **Sensor (optional):**
   - Screw it to the chamber's post, chip facing the vents.
   - Run its wires through the chamber notch, under the battery and through the notch above the battery connector.
   - Solder them: SDA to the XIAO's D4 (GPIO5), SCL to D5 (GPIO6), 3V3 to 3V3, GND to GND. The extension pads work too: J2 pin 1 SDA, J2 pin 2 SCL, J4 pin 5 3.3 V, J4 pin 6 GND.
8. **Battery (optional):** seat it between the support plate's ribs. Check the polarity and plug it in.
9. **Back cover:** fit it so the plungers line up with the four side buttons, and fasten it with the M3 screws.
10. **Switch and lid:** put the switch cap on the slide switch, then press the lid onto the board box (a friction fit).
11. **Stand:** clip the stand into its holder, or hang the case on a screw by its keyhole.

The lid's labels are the buttons: **SETUP** (KEY1, portal), **REFRESH** (KEY2), **PAGE** (KEY3) and **RESET**.

## Previewing layouts on a PC

Two tools build the firmware's own drawing code for a computer and save what it draws as pictures, in each panel's measured inks. That's how the previews above were made, with `--balance`, which white-balances every panel to the same white. `python tools/showcase.py` redraws all of them from the weather saved in `tools/sim480/data/newyork`.

- **[tools/sim480](tools/sim480/README.md):** the 800×480 layouts, plus the 4.26" pages.
  - `--panel=` picks the panel: `e6` (Spectra 6), `bwv2` (black and white), `3c` (three-colour), `4g426` (EE05) or `4g75` (the 7.5" in four greys).
  - `--locale=en_US` draws a real device's page from its own config.json and replies saved by `fetch_us.py`. Other locales draw saved sample data for Israel or Kraków.
  - `SIM480_RAIN=1` adds made-up showers.
- **[tools/sim709](tools/sim709/README.md):** the 7.09" layout, with sample weather: day, night, alerts, dark mode, errors. `--weather=` draws the weather sim480 parsed instead (`SIM480_DUMP`), so the two show the same.

Both need Python with Pillow (and numpy for sim480) and a C++17 compiler: g++ or clang++, or MinGW-w64 on Windows.

## Troubleshooting

During an outage, the last weather stays on screen, marked as old, with the reason in the status bar. By default it stays for as long as the outage lasts; set `sleep.outage_grace_minutes` (the portal's **When the connection is lost**) to show the error screens below after 3 to 24 hours instead. After a button press or reset, an error shows at once. The portal's **Diagnostics** section has the details of the last failure. To see the outage behaviour without unplugging your router, build once with `SIMULATE_OUTAGE` defined.

<table>
<tr>
<td width="30%"><img src="showcase/error-battery.png" alt="Low battery screen" /></td>
<td>

**Low battery.**
- **When:** below `low_voltage_mv` (default 3.462 V, about 10 %).
- **What happens:** the low-battery page stays until the battery is charged, drawn in black on white and redrawn once a day. While low, the device checks every 30 minutes, or every 120 minutes below `very_low_voltage_mv`.
- **Critical:** below `crit_low_voltage_mv` (3.404 V) it hibernates until reset.

</td>
</tr>
<tr>
<td><img src="showcase/error-wifi.png" alt="WiFi connection failed screen" /></td>
<td>

**WiFi connection.** The second line says why: wrong password, network not found, no response, and so on. The device retries every `wifi_retry_interval_minutes` (default 15) and recovers by itself. On mesh networks it picks the strongest access point.

</td>
</tr>
<tr>
<td><img src="showcase/error-api.png" alt="API error screen" /></td>
<td>

**API error.** A request to weather.gov or Open-Meteo failed. The first line names the service and the step, the second the HTTP status, or a client error if it's 0 or less. The device retries at the next update. AirNow failures never show here: the air quality falls back to Open-Meteo.

</td>
</tr>
<tr>
<td><img src="showcase/error-time.png" alt="Time synchronization failed screen" /></td>
<td>

**Time server error.** The time couldn't be fetched from `ntp_server_1`/`_2`. This sometimes happens right after a flash; press reset or wait for the retry. If it persists, choose closer time servers or raise `ntp_timeout_ms`.

</td>
</tr>
</table>

The pictures are the firmware's own error screens, drawn by the simulator on the 7.3" colour panel (`SIM480_ERRORS=1`).

## Licensing and credits

weathergov-epd is a fork of [esp32-weather-epd](https://github.com/lmarzen/esp32-weather-epd) by Luke Marzen, and like it is licensed under the [GNU General Public License v3.0](LICENSE). The EE05 case is a remix of Seeed Studio's enclosure. Bundled tools, fonts and icons:

| Name | License | Description |
|---|---|---|
| [Adafruit-GFX-Library: fontconvert](https://github.com/adafruit/Adafruit-GFX-Library/tree/master/fontconvert) | [BSD License](fonts/fontconvert/license.txt) | Preprocesses fonts for the Adafruit_GFX library. |
| [pollutant-concentration-to-aqi](https://github.com/lmarzen/pollutant-concentration-to-aqi) | [GNU LGPL v2.1](platformio/lib/pollutant-concentration-to-aqi/LICENSE) | Converts pollutant concentrations to an AQI. |
| [InkyPi weather icons](https://github.com/fatihak/InkyPi) | [GNU GPL v3.0](https://github.com/fatihak/InkyPi/blob/main/LICENSE) | Full-colour icon artwork by Faith Akici, reduced to e-paper inks by tools/generate_color_icons.py. |
| Saved weather for the previews (tools/sim480/data) | weather.gov: public domain; [Open-Meteo](https://open-meteo.com/): [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/); IMS and Google as their services allow | Forecasts and readings the simulators draw from. |
| [E-paper LUT research](https://github.com/jonasniesner/epaper-lut-research) by Jonas Niesner, building on findings by [Nic Limper](https://github.com/nlimper) | Code MIT, documentation CC BY 4.0 | The 7.09" and E1002 waveform table format, charge check and the 7.09" fast-refresh recipe behind `fast_refresh` (epd709_lut.cpp follows his codec and recipe). No waveform tables are included: each device builds its own from its panel. |
| [Open X4 community-sdk](https://github.com/open-x4-epaper/community-sdk) | MIT | Two of the three waveforms behind `fast_refresh` on the EE05's 4.26" panel (epd426_waves.h, with its notice). |
| [NASA LRO lunar map](https://svs.gsfc.nasa.gov/4720) | Public domain | The moon on the 7.5" four-grey, 7.09" and 4.26" layouts (tools/moon). |
| [Bitter](https://fonts.google.com/specimen/Bitter), [Lato](https://fonts.google.com/specimen/Lato), [Montserrat](https://fonts.google.com/specimen/Montserrat), [Open Sans](https://fonts.google.com/specimen/Open+Sans), [Poppins](https://fonts.google.com/specimen/Poppins), [Quicksand](https://fonts.google.com/specimen/Quicksand), [Raleway](https://fonts.google.com/specimen/Raleway), [Heebo](https://fonts.google.com/specimen/Heebo) | [SIL OFL v1.1](http://scripts.sil.org/OFL) | Font families |
| [NV Lodestar](https://github.com/nicoverbruggen/ebook-fonts/tree/f875aca) | [SIL OFL v1.1](fonts/ttf/Lodestar-OFL.txt) | Lodestar B+ display fonts |
| [GNU FreeFont](https://www.gnu.org/software/freefont/) | [GNU GPL v3.0](https://www.gnu.org/software/freefont/license.html) | Font family |
| [Roboto](https://fonts.google.com/specimen/Roboto), [Roboto Mono](https://fonts.google.com/specimen/Roboto+Mono), [Roboto Slab](https://fonts.google.com/specimen/Roboto+Slab) | [Apache License v2.0](https://www.apache.org/licenses/LICENSE-2.0) | Font families |
| [Ubuntu font](https://design.ubuntu.com/font) | [Ubuntu Font Licence v1.0](https://ubuntu.com/legal/font-licence) | Font family |
| [Weather Themed Icons](https://github.com/erikflowers/weather-icons) | [SIL OFL v1.1](http://scripts.sil.org/OFL) | (wi-**.svg) Weather icons by Lukas Bischoff/Erik Flowers. |
| [Google Icons](https://fonts.google.com/icons) | [Apache License v2.0](https://www.apache.org/licenses/LICENSE-2.0) | (battery**.svg, visibility_icon.svg) Battery and visibility icons. |
| [Biological Hazard Symbol](https://svgsilh.com/image/37775.html) | [CC0 v1.0](https://en.wikipedia.org/wiki/Public_domain) | (biological_hazard_symbol.svg) |
| [House Icon](https://seekicon.com/free-icon/house_16) | [MIT License](http://opensource.org/licenses/mit-license.html) | (house.svg) |
| [Indoor temperature/humidity icons](icons/svg) | [SIL OFL v1.1](http://scripts.sil.org/OFL) | (house_**.svg) |
| [Ionizing Radiation Symbol](https://svgsilh.com/image/309911.html) | [CC0 v1.0](https://creativecommons.org/publicdomain/zero/1.0/) | (ionizing_radiation_symbol.svg) |
| [Phosphor Icons](https://github.com/phosphor-icons/homepage) | [MIT License](http://opensource.org/licenses/mit-license.html) | (wifi**.svg, warning_icon.svg, error_icon.svg) |
| [Wind Direction Icon](https://www.onlinewebfonts.com/icon/251550) | [CC BY v3.0](http://creativecommons.org/licenses/by/3.0) | (meteorological_wind_direction_**deg.svg) |
