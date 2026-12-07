// CWSL_7RadioSpectrum v1.1.22 (2026-10-09)
// Reads IQ from CWSL_Tee shared memory produced by CW Skimmer Server
// and draws 192 kHz spectrum, 3D FFT surface and waterfall for all 7 receivers
// using DirectX 12.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <objidl.h>
#include "SpectrumApp.h"
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <vector>
#include <string>

static void parseArgs(int& smNumber, bool& simulate)
{
    const wchar_t* p = GetCommandLineW();
    if (!p) return;

    std::vector<std::wstring> args;
    while (*p) {
        while (*p == L' ' || *p == L'\t') ++p;
        if (!*p) break;
        std::wstring tok;
        if (*p == L'"') {
            ++p;
            while (*p && *p != L'"') tok.push_back(*p++);
            if (*p == L'"') ++p;
        } else {
            while (*p && *p != L' ' && *p != L'\t') tok.push_back(*p++);
        }
        args.push_back(std::move(tok));
    }

    for (size_t i = 1; i < args.size(); ++i) {
        const std::wstring& a = args[i];
        if (a == L"--simulate" || a == L"-s") {
            simulate = true;
        } else if ((a == L"--sm" || a == L"-m") && i + 1 < args.size()) {
            smNumber = _wtoi(args[++i].c_str());
        } else if (a.rfind(L"--sm=", 0) == 0) {
            smNumber = _wtoi(a.c_str() + 5);
        }
    }
}

int APIENTRY wWinMain(HINSTANCE hInst, HINSTANCE, LPWSTR, int)
{
    int  smNumber = -1;
    bool simulate = false;
    parseArgs(smNumber, simulate);

    SpectrumApp app;
    if (!app.init(hInst, smNumber, simulate))
        return 1;
    return app.run();
}
