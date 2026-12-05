#include "ATM.hpp"
#include "gui/ATMWindow.hpp"
#include "gui/Theme.hpp"

#include <commctrl.h>

#ifdef _MSC_VER
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
#endif

#include <exception>

namespace {

struct GdiPlusGuard {
    ULONG_PTR token = 0;
    bool ok = false;

    GdiPlusGuard() {
        Gdiplus::GdiplusStartupInput input;
        ok = (Gdiplus::GdiplusStartup(&token, &input, nullptr) == Gdiplus::Ok);
    }

    ~GdiPlusGuard() {
        if (ok) {
            Gdiplus::GdiplusShutdown(token);
        }
    }
};

} // namespace

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE /*hPrevInstance*/, LPSTR /*lpCmdLine*/, int nCmdShow) {
    SetProcessDPIAware();

    INITCOMMONCONTROLSEX icc{};
    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_STANDARD_CLASSES;
    InitCommonControlsEx(&icc);

    GdiPlusGuard gdiPlus;
    if (!gdiPlus.ok) {
        MessageBoxW(nullptr, L"Failed to initialize GDI+.", L"ATM Simulator Error", MB_OK | MB_ICONERROR);
        return 1;
    }

    try {
        bank::ATM atm("accounts.txt", "transactions.txt", "audit.txt");
        atm.initialize();

        bank::gui::ATMWindow window(atm);
        if (!window.create(hInstance, nCmdShow)) {
            MessageBoxW(nullptr, L"Failed to create the ATM GUI window.",
                        L"ATM Simulator Error", MB_OK | MB_ICONERROR);
            return 1;
        }
        return window.runMessageLoop();
    } catch (const std::exception& ex) {
        const std::wstring msg = bank::gui::theme::toWide(ex.what());
        MessageBoxW(nullptr, msg.c_str(), L"ATM Simulator Fatal Error", MB_OK | MB_ICONERROR);
        return 1;
    }
}
