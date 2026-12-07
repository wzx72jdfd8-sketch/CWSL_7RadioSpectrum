# CWSL 7-Radio Spectrum

A small Windows viewer that shows the live spectrum of up to **seven receivers at once**, read from the **192 kHz CWSL_Tee** rings that **CW Skimmer Server** (SkimSrv) publishes.

Author: **M Benton, G0TTV** (with Grok).

| | |
|---|---|
| Current version | **1.0** (first public build, 9 September 2026) |
| Platform | Windows, 32-bit (x86) executable (also runs on 64-bit Windows) |
| Input | CWSL_Tee shared-memory rings `CWSL0Band` to `CWSL6Band` at 192 kHz |
| Download | [`CWSL_7RadioSpectrum.exe.zip`](https://github.com/wzx72jdfd8-sketch/CWSL_7RadioSpectrum/raw/main/CWSL_7RadioSpectrum.exe.zip) |
| Docs | [User guide](docs/USER_GUIDE.md), [Changelog](CHANGELOG.md) |

## What it is

If you run several SDR receivers through CWSL and Skimmer Server, each one is published as a CWSL_Tee "band" ring. This viewer opens the rings read-only and draws one spectrum per receiver (RX0 to RX6) in a single window. Each row is labelled with the receiver number, its local-oscillator (LO) frequency in MHz and its span in kHz. It is a quick way to see what all seven receivers are hearing without opening seven separate tools.

It only reads. It does not control the radios, change Skimmer Server's settings or transmit.

## What you need

- Windows with **CW Skimmer Server** (Afreet SkimSrv) installed and running.
- **CWSL_Tee** installed in the Skimmer Server folder (`CWSL_Tee.dll` and `CWSL_Tee.cfg`), selected as the Skimmer's source, so that it publishes the rings.
- Skimmer Server set to **192 kHz** sample rate, with the receiver slices you want enabled.
- Nothing else to install. It is a single `.exe`.

CWSL and CW Skimmer are by Alex Shovkoplyas VE3NEA / Afreet Software and are not part of this repository.

## Install

1. Download `CWSL_7RadioSpectrum.exe.zip` from the link above.
2. Unzip it anywhere (for example `C:\Radio\CWSL_7RadioSpectrum\`).
3. Run `CWSL_7RadioSpectrum.exe`. No installer, no registry entries.

Windows SmartScreen may warn about an unsigned program from an unknown publisher. The executable is not code-signed. Only run it if you trust where you got it.

## Use

1. Start Skimmer Server first and enable the receivers (slices) you want at 192 kHz.
2. Run `CWSL_7RadioSpectrum.exe` with no arguments for live mode.
3. The window title reads `CWSL#Band @ 192 kHz (CWSL_Tee)` when it is connected to live rings.

**Offline demo:** run `CWSL_7RadioSpectrum.exe --simulate`. It draws simulated 192 kHz data, with no Skimmer Server needed. The title shows `SIMULATE 192 kHz`. Use it to check the program runs on your PC.

See the [user guide](docs/USER_GUIDE.md) for more.

## Settings

There are none. The program has no config file, no menus of options and no registry settings. The one command-line option is `--simulate`.

## Troubleshooting

| Symptom | Likely cause and fix |
|---|---|
| Message "No CWSL_Tee rings open. Enable band slices in Skimmer Server (192 kHz), or run with --simulate." and title shows `NO CWSL_Tee` | Skimmer Server is not running, CWSL_Tee is not selected as its source, or no slices are enabled. Start SkimSrv first, then re-run the viewer. |
| Some rows are blank | Those receivers are not enabled in Skimmer Server. Enable more slices. |
| Spans show less than 192 kHz | Skimmer is running at 96 or 48 kHz. Set it to 192 kHz. |
| Nothing updates | Skimmer Server stopped or was restarted. Close and re-run the viewer. |
| SmartScreen warning | The exe is unsigned. See Install. |
| Works with `--simulate` but not live | The viewer is fine. The problem is on the CWSL_Tee / Skimmer Server side. |

## Known limitations

- 32-bit executable. The source is not published in this repository, only the built `.exe`.
- No version number is shown inside the program. The version above is the repository release.
- Not tested with the standalone CW Skimmer (non-Server), only Skimmer Server is documented here.
- No licence file is included yet. All rights reserved by the author until one is added.

## Version and changelog

Current: **1.0**. See [CHANGELOG.md](CHANGELOG.md).

## Credits

Written by **M Benton, G0TTV**, with Grok. CWSL / CWSL_Tee and CW Skimmer by VE3NEA (Afreet Software).

73 de G0TTV
