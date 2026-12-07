# Changelog

## 1.1.22 - 2026-10-09
Source for the 1.1.x series is now published in this repository (`src/`, solution and project files, WiX installer sample). The x64 build, `CWSL_7RadioSpectrum_v1.1.22_x64.zip`, is attached to the [v1.1.22 release](https://github.com/wzx72jdfd8-sketch/CWSL_7RadioSpectrum/releases/tag/v1.1.22) and was built by GitHub Actions from this source. The older `CWSL_7RadioSpectrum.exe.zip` in the repository is 1.0.

Per-release notes for 1.1.0 to 1.1.21 were not kept, so the list below is what the 1.1.22 source contains compared with 1.0, not a version-by-version history.

- DirectX 12 renderer. Build Release | x64 (preferred); a Win32 configuration also exists in the project. It needs Windows 10 or 11 with DirectX 12.
- 2D view (spectrum plus waterfall) and a 3D surface view, switched with a button or `3` / `V` / Space.
- Mode zoom buttons WSPR, FT2, FT4 and FT8 (3 kHz windows), a Reset zoom button, and zoom in / out by button, `+` / `-` keys or Ctrl + mouse wheel.
- Double-click a pane to view one receiver full-window.
- USB speaker monitor: right-click a frequency to listen on the default Windows speaker (192 kHz to 12 kHz audio, 300 Hz to 3 kHz filter). Fine-tune with the wheel or arrow keys, drag the dial marker, `L` toggles sideband, AGC button or `A` toggles AGC. Receive only.
- `--sm <n>` selects a second ring set (CWSL_Tee`<n>`). `--simulate` offline demo is kept.
- Window title shows `Specktrom v1.1.22`.
- Installer sample (`installer/Product.wxs`) updated to 1.1.22.0.

## Documentation - 2026-12-07
- Full README (requirements, install, use, troubleshooting, limitations).
- Added this changelog and `docs/USER_GUIDE.md`.
- No new program build. The exe is unchanged from 1.0.

## 1.0 - 2026-09-09
First public build.

- Shows up to seven receivers (RX0 to RX6) in one window.
- Reads the 192 kHz CWSL_Tee rings `CWSL<n>Band` read-only. A second-instance ring name form (`CWSL<n>Band<m>`, for CWSL_Tee<m>) is also built in.
- Each row shows the receiver number, LO frequency (MHz) and span (kHz).
- `--simulate` offline demo mode with no Skimmer Server needed.
- Clear on-screen message and `NO CWSL_Tee` title when no rings are found.
- Distributed as `CWSL_7RadioSpectrum.exe.zip` (32-bit Windows executable).
