# CWSL 7-Radio Spectrum

A Windows viewer that shows the live spectrum and waterfall of up to **seven receivers at once**, read from the **192 kHz CWSL_Tee** rings that **CW Skimmer Server** (SkimSrv) publishes. Version 1.1.x adds a 3D view, mode zoom buttons and a USB speaker monitor.

Author: **M Benton, G0TTV**.

| | |
|---|---|
| Current version | **1.1.22** (9 October 2026), source in [`src/`](src) |
| Download | **1.1.22 (x64)**: [`CWSL_7RadioSpectrum_v1.1.22_x64.zip`](https://github.com/wzx72jdfd8-sketch/CWSL_7RadioSpectrum/releases/download/v1.1.22/CWSL_7RadioSpectrum_v1.1.22_x64.zip) from the [v1.1.22 release](https://github.com/wzx72jdfd8-sketch/CWSL_7RadioSpectrum/releases/tag/v1.1.22). The old **1.0** build (32-bit, 9 September 2026) is still here as [`CWSL_7RadioSpectrum.exe.zip`](https://github.com/wzx72jdfd8-sketch/CWSL_7RadioSpectrum/raw/main/CWSL_7RadioSpectrum.exe.zip). |
| Platform | Windows 10 or 11 with DirectX 12 (1.1.x) |
| Input | CWSL_Tee shared-memory rings `CWSL0Band` to `CWSL6Band` at 192 kHz |
| Build | Visual Studio, open `CWSL_7RadioSpectrum.sln` (Release, x64 preferred) |
| Docs | [User guide](docs/USER_GUIDE.md), [Changelog](CHANGELOG.md) |

## What it is

If you run several SDR receivers through CWSL and Skimmer Server, each one is published as a CWSL_Tee "band" ring. This viewer opens the rings read-only and draws one pane per receiver (RX0 to RX6) in a single window. Each pane header shows the receiver number, its local-oscillator (LO) frequency in MHz and its state. It is a quick way to see what all seven receivers are hearing without opening seven separate tools.

It does not control the radios, change Skimmer Server's settings or transmit.

## What you need

- Windows with **CW Skimmer Server** (Afreet SkimSrv) installed and running.
- **CWSL_Tee** installed in the Skimmer Server folder (`CWSL_Tee.dll` and `CWSL_Tee.cfg`), selected as the Skimmer's source, so that it publishes the rings.
- Skimmer Server set to **192 kHz** sample rate, with the receiver slices you want enabled.
- To build 1.1.22: Visual Studio with the C++ desktop workload and the Windows SDK (it links `d3d12`, `dxgi` and `d3dcompiler`).

CWSL and CW Skimmer are by Alex Shovkoplyas VE3NEA / Afreet Software and are not part of this repository.

## Run or build 1.1.22

To run it, download the zip above, unzip it and run `CWSL_7RadioSpectrum.exe` (use `--simulate` to try it without CWSL). The release is built from this source by GitHub Actions (`.github/workflows/release.yml`).

To build it yourself:

1. Open `CWSL_7RadioSpectrum.sln` in Visual Studio and build **Release | x64**.
2. Start Skimmer Server first and enable the slices you want at 192 kHz.
3. Run `CWSL_7RadioSpectrum.exe`. The title reads `Specktrom v1.1.22`.

```
CWSL_7RadioSpectrum.exe             live, Skimmer Server ring set 0
CWSL_7RadioSpectrum.exe --sm 1      live, second ring set (CWSL_Tee1)
CWSL_7RadioSpectrum.exe --simulate  offline demo, no Skimmer Server needed
```

In live mode the title is `Specktrom v1.1.22`, with `Tee <n>` added when `--sm <n>` is used. The demo shows `SIMULATE`. Use it to check the program runs on your PC.

## Using 1.1.22 (short version)

- **2D | 3D** button (or `3`, `V`, Space) switches between spectrum plus waterfall and a 3D surface.
- **WSPR / FT2 / FT4 / FT8 3 kHz** buttons (keys `1`, `2`, `4`, `8`) zoom each pane to a 3 kHz window at that mode's frequency for the band, and start the USB monitor there. **Reset zoom** (`0` or `R`) goes back to the full 192 kHz.
- **+ / -** buttons (also `+`/`-` keys, or Ctrl + mouse wheel) halve or double the zoom span.
- Double-click a pane to show that receiver full-window. Double-click or Esc to go back.
- **Right-click** a frequency to listen to it on the default Windows speaker (USB, 12 kHz audio). Right-click the same spot again, press `S`, or press Esc to stop. While listening, the mouse wheel or left/right arrows fine-tune (10 Hz per notch, Shift for 50 Hz), you can drag the dial marker, `L` toggles the sideband and `A` (or the AGC button) toggles AGC.

The speaker monitor is receive only. See the [user guide](docs/USER_GUIDE.md) for more.

## Settings

There are none. No config file and no registry settings. Command-line options: `--simulate` and `--sm <n>`.

## Troubleshooting

| Symptom | Likely cause and fix |
|---|---|
| Message "No CWSL_Tee rings open. Enable 192 kHz slices in Skimmer Server, or run --simulate." | Skimmer Server is not running, CWSL_Tee is not selected as its source, or no slices are enabled. Start SkimSrv first, then re-run the viewer. |
| Some panes are blank | Those receivers are not enabled in Skimmer Server. Enable more slices. |
| Spans show less than 192 kHz | Skimmer is running at 96 or 48 kHz. Set it to 192 kHz. |
| Nothing updates | Skimmer Server stopped or was restarted. Close and re-run the viewer. |
| "DirectX 12 init failed" | 1.1.x needs Windows 10 or 11 with a DirectX 12 graphics driver. |
| SmartScreen warning | The exe is unsigned. Only run it if you trust where you got it. |
| Works with `--simulate` but not live | The viewer is fine. The problem is on the CWSL_Tee / Skimmer Server side. |

## Known limitations

- The 1.1.22 download is 64-bit only and unsigned. The older 1.0 download is 32-bit with no DirectX 12 and no USB monitor.
- The per-version history between 1.0 and 1.1.22 was not recorded. See the [changelog](CHANGELOG.md).
- Not tested with the standalone CW Skimmer (non-Server), only Skimmer Server.
- No licence file is included yet. All rights reserved by the author until one is added.
- `installer/Product.wxs` is a WiX 3 sample that packages a 32-bit build. It is not part of the normal build.

## Version and changelog

Current: **1.1.22**. See [CHANGELOG.md](CHANGELOG.md).

## Credits

Written by **M Benton, G0TTV**. CWSL / CWSL_Tee and CW Skimmer by VE3NEA (Afreet Software).

73 de G0TTV
