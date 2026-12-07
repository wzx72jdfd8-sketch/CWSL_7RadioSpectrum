# CWSL 7-Radio Spectrum - User guide

By M Benton, G0TTV. Applies to version 1.0.

## 1. How it works

CW Skimmer Server with the CWSL_Tee plug-in publishes each receiver's I/Q stream in Windows shared memory, as rings named `CWSL0Band`, `CWSL1Band` and so on, each with a matching Windows event used to signal new data. This viewer opens those rings and events **read-only**, takes the 192 kHz stream from each and draws one spectrum row per receiver.

Because it only reads, you can leave it running next to Skimmer Server and your other CWSL tools. It never changes SkimSrv or the radios.

If you run a second Skimmer instance using `CWSL_Tee1.dll`, the rings are named with a trailing instance number (for example `CWSL0Band1`). The program has a matching mode and shows `CWSL#Band<n> @ 192 kHz (CWSL_Tee<n>)` in the title. How that mode is selected is not documented here yet.

## 2. Set up Skimmer Server

1. Copy `CWSL_Tee.dll` and `CWSL_Tee.cfg` into the Skimmer Server folder (usually `C:\Program Files (x86)\Afreet\SkimSrv`).
2. In Skimmer Server, open the Skimmer tab and select **CWSL_Tee on ...** as the source.
3. Set the sample rate to **192 kHz**. At 96 or 48 kHz each receiver covers less spectrum.
4. Enable the receivers (slices) you want to see, up to seven.
5. Start Skimmer Server **before** the viewer.

## 3. Run the viewer

| Command | What it does |
|---|---|
| `CWSL_7RadioSpectrum.exe` | Live mode. Connects to the CWSL_Tee rings. |
| `CWSL_7RadioSpectrum.exe --simulate` | Offline demo with simulated 192 kHz data. |

## 4. Reading the display

Each row is labelled like:

`RX2  <name>   LO 14.100 MHz   span 192 kHz (192000 Hz)   <state>`

- **RX n**: the receiver (ring) number, 0 to 6.
- **LO**: the receiver's local-oscillator centre frequency, in MHz.
- **span**: the width of spectrum shown. At 192 kHz sampling this is 192 kHz.
- A frequency scale in MHz is drawn along each row.
- The window title shows the mode: `CWSL#Band @ 192 kHz (CWSL_Tee)` for live, `SIMULATE 192 kHz` for the demo, and `NO CWSL_Tee` when no rings were found.

## 5. Troubleshooting

**"No CWSL_Tee rings open"**
Skimmer Server is not running, CWSL_Tee is not the selected source, or no slices are enabled. Fix those, then re-run the viewer.

**Only some receivers show**
Only enabled slices publish rings. Enable the others in Skimmer Server.

**Wrong or narrow span**
Check the Skimmer sample rate is 192 kHz.

**It stopped updating after restarting Skimmer Server**
Close and re-run the viewer after Skimmer Server restarts.

**Check the program itself**
Run with `--simulate`. If that works, the viewer is fine and the problem is the CWSL_Tee / Skimmer Server side.

**Windows SmartScreen warning**
The `.exe` is not code-signed. Choose More info, then Run anyway, only if you trust the source.

## 6. Limits

- 32-bit Windows executable, built with Visual Studio (Release).
- Source code is not in this repository.
- Tested with Skimmer Server and CWSL_Tee, not with standalone CW Skimmer.
- No settings file and no options other than `--simulate`.

## 7. Credits

M Benton, G0TTV (with Grok). CWSL, CWSL_Tee and CW Skimmer are by VE3NEA / Afreet Software.
