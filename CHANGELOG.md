# Changelog

## 1.0 - 2026-09-09
First public build.

- Shows up to seven receivers (RX0 to RX6) in one window.
- Reads the 192 kHz CWSL_Tee rings `CWSL<n>Band` read-only. A second-instance ring name form (`CWSL<n>Band<m>`, for CWSL_Tee<m>) is also built in.
- Each row shows the receiver number, LO frequency (MHz) and span (kHz).
- `--simulate` offline demo mode with no Skimmer Server needed.
- Clear on-screen message and `NO CWSL_Tee` title when no rings are found.
- Distributed as `CWSL_7RadioSpectrum.exe.zip` (32-bit Windows executable).

## Documentation - 2026-12-07
- Full README (requirements, install, use, troubleshooting, limitations).
- Added this changelog and `docs/USER_GUIDE.md`.
- No new program build. The exe is unchanged from 1.0.
