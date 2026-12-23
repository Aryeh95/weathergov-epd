/* Configuration web portal declarations for esp32-weather-epd.
 * Copyright (C) 2022-2026  Luke Marzen
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#ifndef __PORTAL_H__
#define __PORTAL_H__

/* Runs the configuration web portal, serving a browser UI (data/portal.html)
 * that edits /config.json on LittleFS -- WiFi, location, schedule, widgets,
 * everything -- without reflashing.
 *
 * The portal is entered from two triggers (see main.cpp):
 *   1. The device is unconfigured (config.json still has the placeholder
 *      WiFi SSID), ex. right after first flash -> hotspot mode.
 *   2. The RST button is pressed twice within one wake window (~a few
 *      seconds apart) -> config mode on the local network.
 *
 * If forceAp is false the portal first tries to join the configured WiFi
 * and serve on the LAN (http://<ip>/ and http://weatherepd.local/); if that
 * fails, or forceAp is true, it starts a WPA2 hotspot "WeatherEPD-Setup"
 * (password PORTAL_AP_PASSWORD) with a captive portal at http://192.168.4.1/.
 *
 * The e-paper shows how to reach the portal. After PORTAL_TIMEOUT minutes
 * with no HTTP activity, or after a saved configuration, the device restarts
 * into its normal wake/sleep cycle -- so the portal costs battery only while
 * it is actually being used.
 *
 * This function never returns.
 */
void runConfigPortal(bool forceAp, bool lowBattery);

/* This firmware's release line, "WGEPD-RELEASE:<profile>/<version>;", and how
 * much of it is the prefix.
 */
const char *releaseLine();
#define RELEASE_LINE_PREFIX_LEN 14

#if defined(PAPER_960)
#include <WebServer.h>
/* The settings page inside live mode (the PaperDIY on USB): the portal's
 * routes on its web server, the page at /settings, every password and key
 * sent out as a placeholder and kept when it comes back unchanged.
 * portalLiveServer() is the server live mode answers on (its own routes
 * added to it); portalLivePoll() restarts once a save or update is done. */
WebServer &portalLiveServer();
void portalLiveBegin(const char *mdnsName);
void portalLivePoll();
#endif

#endif
