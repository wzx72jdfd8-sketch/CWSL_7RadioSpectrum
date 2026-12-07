# CWSL 7-Radio Spectrum - User guide

By M Benton, G0TTV. Applies to source version 1.1.22. Download 1.1.22 from the [v1.1.22 release](https://github.com/wzx72jdfd8-sketch/CWSL_7RadioSpectrum/releases/tag/v1.1.22). The older `.exe.zip` in the repository is version 1.0, which has none of the 1.1.x features in sections 4 to 6.

## 1. How it works

CW Skimmer Server with the CWSL_Tee plug-in publishes each receiver's I/Q stream in Windows shared memory, as rings named `CWSL0Band`, `CWSL1Band` and so on, each with a matching Windows event used to signal new data. This viewer opens those rings and events **read-only**, takes the 192 kHz stream from each and draws one pane per receiver.

Because it only reads, you can leave it running next to Skimmer Server and your other CWSL tools. It never changes SkimSrv or the radios.

If you run a second Skimmer instance using `CWSL_Tee1.dll`, start the viewer with `--sm 1`. The rings are then named with a trailing instance number (for example `CWSL0Band1`) and the title shows `Tee 1`.

## 2. Set up Skimmer Server

1. Copy `CWSL_Tee.dll` and `CWSL_Tee.cfg` into the Skimmer Server folder (usually `C:\Program Files (x86)\Afreet\SkimSrv`).
2. In Skimmer Server, open the Skimmer tab and select **CWSL_Tee on ...** as the source.
3. Set the sample rate to **192 kHz**. At 96 or 48 kHz each receiver covers less spectrum.
4. Enable the receivers (slices) you want to see, up to seven.
5. Start Skimmer Server **before** the viewer.

## 3. Build and run 1.1.22

Open `CWSL_7RadioSpectrum.sln` in Visual Studio and build **Release | x64** (preferred). It links `d3d12`, `dxgi` and `d3dcompiler` and needs Windows 10 or 11 with DirectX 12.

| Command | What it does |
|---|---|
| `CWSL_7RadioSpectrum.exe` | Live mode. Connects to the CWSL_Tee rings. |
| `CWSL_7RadioSpectrum.exe --sm 1` | Live mode on the second ring set (`CWSL_Tee1`). |
| `CWSL_7RadioSpectrum.exe --simulate` | Offline demo with simulated 192 kHz data. |

## 4. Reading the display

Each pane header reads like:

`RX2  <name>   LO 14.100 MHz   LIVE   [<mode>]  zoom SPAN 192 kHz`

- **RXn**: the receiver (ring) number, 0 to 6.
- **LO**: the receiver's local-oscillator centre frequency, in MHz.
- **LIVE**, **SIM** or **NO CWSL_Tee**: connected, simulated, or no ring found.
- **zoom**: the current zoom: `SPAN` (full or custom span), or `WSPR`, `FT2`, `FT4`, `FT8`, followed by the window width.
- While the USB monitor runs, the header adds `USB xx.xxxxxx MHz -> SPK` (or `LSB`) and `AGC on` / `AGC off`, and a cyan line marks the USB dial.
- Hovering shows the frequency under the mouse in Hz and MHz.
- The window title is `Specktrom v1.1.22`, with `Tee <n>` for `--sm <n>` and `SIMULATE` for the demo.

## 5. Controls

| Control | Action |
|---|---|
| **2D / 3D** button, `3`, `V`, Space | Switch between spectrum plus waterfall (2D) and a 3D surface. |
| **WSPR 3 kHz**, `1` | Zoom to a 3 kHz window at the WSPR frequency for that band and start the USB monitor there. |
| **FT2 3 kHz**, `2` | Same for FT2. |
| **FT4 3 kHz**, `4` | Same for FT4. |
| **FT8 3 kHz**, `8` | Same for FT8. |
| **Reset zoom**, `0`, `R` | Back to the full 192 kHz span. |
| **+** / **-** buttons, `+` / `-` keys, Ctrl + wheel | Halve / double the zoom span. |
| Double-click a pane | Show that receiver full-window. Double-click again or press Esc to go back. |
| **AGC** button, `A` | Toggle AGC for the USB monitor. The mode buttons turn AGC off. |

## 6. USB speaker monitor

Right-click the spectrum or waterfall at a frequency. The viewer mixes that carrier to DC, decimates 192 kHz to 12 kHz and plays it on the default Windows speaker.

- Right-click the same spot again, press `S`, or press Esc to stop. Right-click outside a pane also stops it.
- While it runs, the mouse wheel and left/right arrows fine-tune the dial: 10 Hz per notch, Shift for 50 Hz. You can also drag the dial marker. The dial stays inside that receiver's 192 kHz slice.
- `L` toggles the sideband (USB or LSB).
- This is a speaker monitor only. It does not transmit.

## 7. Troubleshooting

**"No CWSL_Tee rings open"**
Skimmer Server is not running, CWSL_Tee is not the selected source, or no slices are enabled. Fix those, then re-run the viewer.

**Only some receivers show**
Only enabled slices publish rings. Enable the others in Skimmer Server.

**Wrong or narrow span**
Check the Skimmer sample rate is 192 kHz.

**It stopped updating after restarting Skimmer Server**
Close and re-run the viewer after Skimmer Server restarts.

**"DirectX 12 init failed"**
1.1.x needs Windows 10 or 11 and a DirectX 12 graphics driver.

**Check the program itself**
Run with `--simulate`. If that works, the viewer is fine and the problem is the CWSL_Tee / Skimmer Server side.

**Windows SmartScreen warning**
The `.exe` is not code-signed. Choose More info, then Run anyway, only if you trust the source.

## 8. Limits

- The 1.1.22 download is 64-bit only and unsigned. You can also build it from the source in `src/`.
- Tested with Skimmer Server and CWSL_Tee, not with standalone CW Skimmer.
- No settings file. Command-line options are `--simulate` and `--sm <n>`.
- No licence file yet. All rights reserved by the author until one is added.

## 9. Credits

M Benton, G0TTV. CWSL, CWSL_Tee and CW Skimmer are by VE3NEA / Afreet Software.
