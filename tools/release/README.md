# Publishing firmware

## Supported downloads

The allowlist in [release.mjs](release.mjs) defines the 9 images. The workflow
checks each binary's target, profile, public key, version and OTA slot size.
An unsupported combination never falls back to a different display.
An image can replace those of earlier releases (`also` in the allowlist): it
is signed and listed under their profiles too, so devices running them are
offered it.

The images with every language are named `en_US`, the one they start in. A
device that ran a Hebrew image and has not saved a language since stays in
Hebrew: the new firmware reads the language from the one it replaced.

| Hardware | Layout | Languages |
| --- | --- | --- |
| XIAO EE04 and reTerminal E1001 | 7.5″ four grey only | All, one image |
| reTerminal E1002 | 7.3″ dashboard or tiles | All, one image each |
| XIAO EE02 | 7.09″ colour, normal rotation | English |
| XIAO EE05 | 4.26″ standard or classic | All, one image each |
| FireBeetle 2 ESP32-E | 7.5″ monochrome or black/white/red | English; finds a BME280, BME680 or SHT4x, or none, by itself |

One-bit Seeed 7.5″ builds remain available for local development only.
A 7.5″ device running one of those builds needs a deliberate migration to the
four-grey build. The portal never automatically changes its driver.
A custom build with other compile-time choices may lose those customizations
when installing stock firmware. Check the profile before updating.

## Rehearse

Pushes to `feat/online-ota` and manual runs of **Firmware releases** compile,
stage, sign, and verify the complete set. They do not create a tag, release,
or Pages deployment. The combined `firmware` artifact expires after seven days.
Each rehearsal generates a disposable key in memory and exports only its
public key in the test manifest. The mock device checks the test signatures
and confirms the production key rejects them. The binaries still embed the
production public key for future updates. Manual upload can install these
binaries, so only use trusted builds.

Run `node tools/portal_test.cjs` for the portal tests. To exercise the browser
upload with real images, extract the **firmware** artifact to a temporary
directory and run `node tools/release/replay.cjs /path/to/extracted/firmware`
from the repository root. It uses the same browser dependencies and local
fixtures as the portal tests. It checks all signatures and simulates the
release host and device. It does not flash hardware.

## The installer page

`install/` is published as `/install/` on the Pages site: it writes a release
to a new board over USB, with [ESP Web Tools](install/esp-web-tools/README.md).
Besides the application each image has a `<profile>.boot.bin`, the bootloader
and the partition table; `release.mjs` checks its chip and partitions, puts
its hash in `manifest.json` and writes one install manifest for each image.
The settings lie outside everything that is written, so they survive unless
the board is erased. Releases made before the page have no boot files and are
not offered there.

The board cards use [install-boards.json](install-boards.json) and the existing
simulator PNGs under `showcase/`. A link ending in `?board=ee04` opens the
corresponding selection without requesting USB access. Web Serial filters
suggest likely USB interfaces, not a hardware identity. **Show all ports**
removes the filter. The WebUSB fallback uses ESP Web Tools’ own driver list.
The separate console reads at 115200 baud and does not start an install.

After generating the site, run `node tools/release/install_test.cjs site`
with `playwright-core` available and `BROWSER` set to the path to Chrome or
Edge. The test serves local files with a simulated serial port; the release
workflow runs it before publishing. When upgrading
ESP Web Tools, update the two bundle imports in `install/serial.js` and check
both the install dialog and console on hardware.

## Publish

1. Check the rehearsal and test the intended firmware on hardware. Merge the
   approved changes to `main`. Review the firmware and workflow changes before
   allowing them to access the signing secret.
2. Push a new version tag on a commit contained in `main`. Formats are
   `v1.2.3`, `v1.2.3-beta.1` and `v1.2.3-dev.1`. Both suffixed formats create
   public prereleases. Every version tag is an explicit publication request.
3. Verify the GitHub Release has the application binaries and `manifest.json`.
   Pages mirrors the two most recently created tagged releases per channel
   from the latest 200 GitHub releases. Older files remain available manually.
   The Pages source must be GitHub Actions and the github-pages environment
   must allow the chosen tags. Retry the publish job after a deployment error.
   The job ends by reading the public catalog, and fails if the new version is
   not in it. Each release needs a commit of its own (Pages keeps one site per
   commit), so a tag on a commit already released is refused.
   It also writes `latest/<profile>.txt`, the newest version on each channel
   for that profile: what a display reads in its daily look for a new version.
4. Check the [catalog](https://aryeh95.github.io/weathergov-epd/catalog.json)
   from a phone, install on a test device, then reopen the portal to confirm
   its version and saved settings. Use a regular Wi-Fi connection with internet
   access if the setup hotspot blocks the phone's internet access.

## Trust and recovery

Store the P-256 PKCS#8 PEM private key as `OTA_SIGNING_KEY` only in the
`ota-signing` GitHub environment. Allow only tags matching `v*.*.*` and no
branches. Do not set a repository secret with the same name. Restrict who
can create version tags. The release workflow checks the tag format and
requires the tagged commit to be in main before signing.
The firmware embeds its public key from `public.der.b64` (base64 SPKI DER).
The secret must match that file. Never put the private key into source,
artifacts, build flags or logs. GitHub secrets cannot be read back. Losing the
key requires a manual firmware update to establish a replacement trust key.
Forks need their own pair, release host and repository links.

The signature covers the UTF-8 prefix `WGEPD1\n<profile>\n<version>\n`
(with actual line feeds) and the exact bytes of the OTA file, using
ECDSA with SHA-256 and a DER signature. The catalog also lists each image's
SHA-256 for manual checks. The device verifies online uploads before committing
the spare partition. A signed older version can be installed deliberately.
The portal asks for extra confirmation before a known downgrade. Older
versions may lack security fixes or handle saved settings differently.
The device does not enforce rollback prevention or enable Secure Boot.

Open setup only on a trusted network. Anyone who can reach the portal can
upload unsigned firmware through `/update`. Manual force mode bypasses both
the hardware target and low battery checks. Use it only for recovery with
reliable external power and a verified file. Both installers check the
battery reading taken at portal startup. The online path rejects force mode.

Devices running builds from before the first release key rotation need one
manual upload of a build with the new public key to accept future releases.
