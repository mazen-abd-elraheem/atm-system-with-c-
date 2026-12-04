#include "gui/ATMWindow.hpp"

#include "CheckingAccount.hpp"
#include "Exceptions.hpp"
#include "SavingsAccount.hpp"
#include "Utils.hpp"

#include <commctrl.h>
#include <dwmapi.h>
#include <windowsx.h>

#include <algorithm>
#include <iomanip>
#include <sstream>

namespace bank::gui {

namespace {

constexpr wchar_t kWindowClassName[] = L"NeoBankATMSimulatorWindow";
constexpr int kSidebarWidth = 248;
constexpr int kMinWindowWidth = 1080;
constexpr int kMinWindowHeight = 680;
constexpr UINT_PTR kEditSubclassId = 42;

constexpr int kEditId1 = 1001;
constexpr int kEditId2 = 1002;
constexpr int kEditId3 = 1003;
constexpr int kEditId4 = 1004;
constexpr int kEditIdPin = 1005;

#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif

std::string formatAccountSummary(const bank::Account& account) {
    std::ostringstream oss;
    oss << account;
    return oss.str();
}

Gdiplus::Color transactionTypeColor(const std::string& type) {
    if (type == "DEPOSIT" || type == "TRANSFER_IN" || type == "INTEREST") {
        return theme::AccentEmerald();
    }
    if (type == "WITHDRAW" || type == "TRANSFER_OUT") {
        return theme::AccentAmber();
    }
    if (type == "OVERDRAFT_FEE") {
        return theme::AccentDanger();
    }
    return theme::AccentCyan();
}

} // namespace

ATMWindow::ATMWindow(bank::ATM& atm)
    : atm_(atm) {}

ATMWindow::~ATMWindow() {
    destroyFontsAndBrushes();
}

bool ATMWindow::create(HINSTANCE instance, int showCommand) {
    instance_ = instance;

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = &ATMWindow::windowProc;
    wc.hInstance = instance_;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    wc.hIconSm = LoadIconW(nullptr, IDI_APPLICATION);
    wc.hbrBackground = nullptr;
    wc.lpszClassName = kWindowClassName;

    if (!RegisterClassExW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        return false;
    }

    RECT desiredRect{0, 0, clientWidth_, clientHeight_};
    const DWORD style = WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN;
    AdjustWindowRectEx(&desiredRect, style, FALSE, 0);

    const int winW = desiredRect.right - desiredRect.left;
    const int winH = desiredRect.bottom - desiredRect.top;
    const int screenW = GetSystemMetrics(SM_CXSCREEN);
    const int screenH = GetSystemMetrics(SM_CYSCREEN);
    const int posX = std::max(0, (screenW - winW) / 2);
    const int posY = std::max(0, (screenH - winH) / 2);

    hwnd_ = CreateWindowExW(
        0,
        kWindowClassName,
        L"Bank Account & ATM Transaction Simulator (EGP)",
        style,
        posX,
        posY,
        winW,
        winH,
        nullptr,
        nullptr,
        instance_,
        this);

    if (!hwnd_) {
        return false;
    }

    enableDarkTitleBar();
    ShowWindow(hwnd_, showCommand);
    UpdateWindow(hwnd_);
    return true;
}

int ATMWindow::runMessageLoop() {
    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return static_cast<int>(msg.wParam);
}

void ATMWindow::enableDarkTitleBar() {
    if (!hwnd_) {
        return;
    }
    const BOOL darkMode = TRUE;
    DwmSetWindowAttribute(hwnd_, DWMWA_USE_IMMERSIVE_DARK_MODE, &darkMode, sizeof(darkMode));
}

void ATMWindow::createFontsAndBrushes() {
    inputFont_ = CreateFontW(
        -16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");

    pinFont_ = CreateFontW(
        -18, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");

    inputBgBrush_ = CreateSolidBrush(theme::kInputBgRef);
}

void ATMWindow::destroyFontsAndBrushes() {
    if (inputFont_) {
        DeleteObject(inputFont_);
        inputFont_ = nullptr;
    }
    if (pinFont_) {
        DeleteObject(pinFont_);
        pinFont_ = nullptr;
    }
    if (inputBgBrush_) {
        DeleteObject(inputBgBrush_);
        inputBgBrush_ = nullptr;
    }
}

HWND ATMWindow::createStyledEdit(int controlId, bool password, int maxChars) {
    DWORD style = WS_CHILD | ES_AUTOHSCROLL;
    if (password) {
        style |= ES_PASSWORD;
    }

    HWND edit = CreateWindowExW(
        0,
        L"EDIT",
        L"",
        style,
        0, 0, 100, 24,
        hwnd_,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(controlId)),
        instance_,
        nullptr);

    if (edit) {
        SendMessageW(edit, WM_SETFONT, reinterpret_cast<WPARAM>(password ? pinFont_ : inputFont_), TRUE);
        SendMessageW(edit, EM_SETLIMITTEXT, static_cast<WPARAM>(maxChars), 0);
        SetWindowSubclass(edit, &ATMWindow::editSubclassProc, kEditSubclassId,
                          reinterpret_cast<DWORD_PTR>(this));
    }
    return edit;
}

void ATMWindow::createChildInputs() {
    input1_.hwnd = createStyledEdit(kEditId1, false, 48);
    input2_.hwnd = createStyledEdit(kEditId2, false, 48);
    input3_.hwnd = createStyledEdit(kEditId3, false, 32);
    input4_.hwnd = createStyledEdit(kEditId4, false, 32);
    pinInput_.hwnd = createStyledEdit(kEditIdPin, true, 4);
    pinInput_.isPassword = true;
}

LRESULT CALLBACK ATMWindow::editSubclassProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam,
                                             UINT_PTR /*subclassId*/, DWORD_PTR refData) {
    auto* self = reinterpret_cast<ATMWindow*>(refData);
    if (self) {
        if (msg == WM_KEYDOWN) {
            if (wParam == VK_RETURN) {
                self->submitCurrentPage();
                return 0;
            }
            if (wParam == VK_TAB) {
                const bool shiftDown = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
                self->focusNextVisibleInput(hwnd, shiftDown);
                return 0;
            }
        } else if (msg == WM_CHAR && (wParam == VK_RETURN || wParam == VK_TAB)) {
            return 0; // Suppress beep
        } else if (msg == WM_SETFOCUS || msg == WM_KILLFOCUS) {
            InvalidateRect(self->hwnd_, nullptr, FALSE);
        }
    }
    return DefSubclassProc(hwnd, msg, wParam, lParam);
}

LRESULT CALLBACK ATMWindow::windowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    ATMWindow* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        self = reinterpret_cast<ATMWindow*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->hwnd_ = hwnd;
    } else {
        self = reinterpret_cast<ATMWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }

    if (self) {
        return self->handleMessage(msg, wParam, lParam);
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

LRESULT ATMWindow::handleMessage(UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE: {
            createFontsAndBrushes();
            createChildInputs();
            RECT rc{};
            GetClientRect(hwnd_, &rc);
            clientWidth_ = std::max(1, static_cast<int>(rc.right - rc.left));
            clientHeight_ = std::max(1, static_cast<int>(rc.bottom - rc.top));
            setPage(Page::Login, false);
            setToast(ToastLevel::Info,
                     "Ready. Sign in with your Account # & 4-digit PIN, or pick a demo card below.");
            return 0;
        }
        case WM_GETMINMAXINFO: {
            auto* mmi = reinterpret_cast<MINMAXINFO*>(lParam);
            mmi->ptMinTrackSize.x = kMinWindowWidth;
            mmi->ptMinTrackSize.y = kMinWindowHeight;
            return 0;
        }
        case WM_SIZE: {
            clientWidth_ = std::max(1, static_cast<int>(LOWORD(lParam)));
            clientHeight_ = std::max(1, static_cast<int>(HIWORD(lParam)));
            rebuildInteractiveLayout();
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_CTLCOLOREDIT: {
            HDC hdcEdit = reinterpret_cast<HDC>(wParam);
            SetTextColor(hdcEdit, theme::kInputTextRef);
            SetBkColor(hdcEdit, theme::kInputBgRef);
            return reinterpret_cast<LRESULT>(inputBgBrush_);
        }
        case WM_COMMAND: {
            if (HIWORD(wParam) == EN_CHANGE && LOWORD(wParam) == kEditIdPin) {
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
            return 0;
        }
        case WM_MOUSEMOVE: {
            if (!mouseTracking_) {
                TRACKMOUSEEVENT tme{};
                tme.cbSize = sizeof(tme);
                tme.dwFlags = TME_LEAVE;
                tme.hwndTrack = hwnd_;
                TrackMouseEvent(&tme);
                mouseTracking_ = true;
            }
            const int x = GET_X_LPARAM(lParam);
            const int y = GET_Y_LPARAM(lParam);
            const int hit = hitTestButton(x, y);
            if (hit != hoveredButtonId_) {
                hoveredButtonId_ = hit;
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
            SetCursor(LoadCursorW(nullptr, hit != -1 ? IDC_HAND : IDC_ARROW));
            return 0;
        }
        case WM_MOUSELEAVE: {
            mouseTracking_ = false;
            if (hoveredButtonId_ != -1 || pressedButtonId_ != -1) {
                hoveredButtonId_ = -1;
                pressedButtonId_ = -1;
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
            return 0;
        }
        case WM_LBUTTONDOWN: {
            const int x = GET_X_LPARAM(lParam);
            const int y = GET_Y_LPARAM(lParam);
            pressedButtonId_ = hitTestButton(x, y);
            if (pressedButtonId_ != -1) {
                SetCapture(hwnd_);
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
            return 0;
        }
        case WM_LBUTTONUP: {
            const int x = GET_X_LPARAM(lParam);
            const int y = GET_Y_LPARAM(lParam);
            const int releasedOn = hitTestButton(x, y);
            const int wasPressed = pressedButtonId_;
            pressedButtonId_ = -1;
            if (GetCapture() == hwnd_) {
                ReleaseCapture();
            }

            std::function<void()> callback;
            if (wasPressed != -1 && releasedOn == wasPressed) {
                for (const auto& btn : buttons_) {
                    if (btn.id == wasPressed && btn.enabled) {
                        callback = btn.onClick;
                        break;
                    }
                }
            }
            InvalidateRect(hwnd_, nullptr, FALSE);
            if (callback) {
                callback();
            }
            return 0;
        }
        case WM_MOUSEWHEEL: {
            if (currentPage_ == Page::AuditLog) {
                const int delta = GET_WHEEL_DELTA_WPARAM(wParam);
                auditScrollOffset_ -= (delta > 0 ? 3 : -3);
                const int maxScroll = std::max(0, static_cast<int>(auditLines_.size()) - 14);
                auditScrollOffset_ = std::clamp(auditScrollOffset_, 0, maxScroll);
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
            return 0;
        }
        case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC hdc = BeginPaint(hwnd_, &ps);
            paint(hdc);
            EndPaint(hwnd_, &ps);
            return 0;
        }
        case WM_DESTROY: {
            if (activeAccount_) {
                atm_.logout(*activeAccount_);
                activeAccount_ = nullptr;
            }
            PostQuitMessage(0);
            return 0;
        }
        default:
            return DefWindowProcW(hwnd_, msg, wParam, lParam);
    }
}

void ATMWindow::setToast(ToastLevel level, const std::string& message) {
    toastLevel_ = level;
    toastMessage_ = message;
    if (hwnd_) {
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

void ATMWindow::clearInputs() {
    setEditText(input1_.hwnd, "");
    setEditText(input2_.hwnd, "");
    setEditText(input3_.hwnd, "");
    setEditText(input4_.hwnd, "");
    setEditText(pinInput_.hwnd, "");
}

void ATMWindow::setPage(Page page, bool clearToast) {
    currentPage_ = page;
    hoveredButtonId_ = -1;
    pressedButtonId_ = -1;
    if (clearToast) {
        toastLevel_ = ToastLevel::None;
        toastMessage_.clear();
    }
    clearInputs();
    if (page == Page::AuditLog) {
        refreshAuditLines();
    }
    if (page != Page::CompareAccounts) {
        compareReport_.clear();
    }
    rebuildInteractiveLayout();
    focusFirstVisibleInput();
    if (hwnd_) {
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

void ATMWindow::hideAllInputs() {
    auto hideOne = [](InputFieldBox& box) {
        box.visible = false;
        if (box.hwnd) {
            ShowWindow(box.hwnd, SW_HIDE);
        }
    };
    hideOne(input1_);
    hideOne(input2_);
    hideOne(input3_);
    hideOne(input4_);
    hideOne(pinInput_);
}

void ATMWindow::placeInput(InputFieldBox& field, const Gdiplus::RectF& boxRect,
                           const std::wstring& label, const std::wstring& placeholder) {
    field.boxRect = boxRect;
    field.label = label;
    field.placeholder = placeholder;
    field.visible = true;

    if (!field.hwnd) {
        return;
    }

    const int padX = 12;
    const int editH = 24;
    const int editX = static_cast<int>(boxRect.X) + padX;
    const int editY = static_cast<int>(boxRect.Y + (boxRect.Height - editH) / 2.0f);
    const int editW = std::max(40, static_cast<int>(boxRect.Width) - padX * 2);

    MoveWindow(field.hwnd, editX, editY, editW, editH, TRUE);
    SendMessageW(field.hwnd, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(placeholder.c_str()));
    ShowWindow(field.hwnd, SW_SHOW);
}

void ATMWindow::focusFirstVisibleInput() {
    InputFieldBox* all[] = {&input1_, &input2_, &input3_, &input4_, &pinInput_};
    for (auto* box : all) {
        if (box->visible && box->hwnd) {
            SetFocus(box->hwnd);
            return;
        }
    }
    if (hwnd_) {
        SetFocus(hwnd_);
    }
}

void ATMWindow::focusNextVisibleInput(HWND current, bool reverse) {
    std::vector<HWND> visible;
    InputFieldBox* all[] = {&input1_, &input2_, &input3_, &input4_, &pinInput_};
    for (auto* box : all) {
        if (box->visible && box->hwnd) {
            visible.push_back(box->hwnd);
        }
    }
    if (visible.size() <= 1) {
        return;
    }
    auto it = std::find(visible.begin(), visible.end(), current);
    if (it == visible.end()) {
        SetFocus(visible.front());
        return;
    }
    std::size_t idx = static_cast<std::size_t>(it - visible.begin());
    if (reverse) {
        idx = (idx == 0) ? visible.size() - 1 : idx - 1;
    } else {
        idx = (idx + 1) % visible.size();
    }
    SetFocus(visible[idx]);
}

std::string ATMWindow::getEditText(HWND edit) {
    if (!edit) {
        return {};
    }
    const int len = GetWindowTextLengthW(edit);
    if (len <= 0) {
        return {};
    }
    std::wstring buf(static_cast<std::size_t>(len) + 1, L'\0');
    GetWindowTextW(edit, buf.data(), len + 1);
    buf.resize(static_cast<std::size_t>(len));
    return bank::utils::trim(theme::toUtf8(buf));
}

void ATMWindow::setEditText(HWND edit, const std::string& text) {
    if (!edit) {
        return;
    }
    const std::wstring wide = theme::toWide(text);
    SetWindowTextW(edit, wide.c_str());
    const int len = static_cast<int>(wide.size());
    SendMessageW(edit, EM_SETSEL, len, len);
}

void ATMWindow::appendPinDigit(char digit) {
    std::string current = getEditText(pinInput_.hwnd);
    if (current.size() >= 4) {
        return;
    }
    current.push_back(digit);
    setEditText(pinInput_.hwnd, current);
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void ATMWindow::backspacePinDigit() {
    std::string current = getEditText(pinInput_.hwnd);
    if (!current.empty()) {
        current.pop_back();
        setEditText(pinInput_.hwnd, current);
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

void ATMWindow::clearPinDigits() {
    setEditText(pinInput_.hwnd, "");
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void ATMWindow::addButton(const Gdiplus::RectF& rect, const std::wstring& label,
                          ButtonStyle style, std::function<void()> onClick,
                          bool active, bool enabled) {
    UiButton btn;
    btn.id = nextButtonId_++;
    btn.rect = rect;
    btn.label = label;
    btn.style = style;
    btn.active = active;
    btn.enabled = enabled;
    btn.onClick = std::move(onClick);
    buttons_.push_back(std::move(btn));
}

int ATMWindow::hitTestButton(int x, int y) const {
    const float fx = static_cast<float>(x);
    const float fy = static_cast<float>(y);
    for (auto it = buttons_.rbegin(); it != buttons_.rend(); ++it) {
        if (it->enabled && it->rect.Contains(fx, fy)) {
            return it->id;
        }
    }
    return -1;
}

void ATMWindow::refreshAuditLines() {
    const auto all = atm_.readAuditLog(200);
    auditLines_.clear();
    for (auto it = all.rbegin(); it != all.rend(); ++it) {
        const std::string& line = *it;
        if (auditFilter_ == AuditFilter::FailedOnly && line.find("[FAILED]") == std::string::npos) {
            continue;
        }
        if (auditFilter_ == AuditFilter::CurrentAccount && activeAccount_) {
            const std::string token = "Account: " + activeAccount_->getAccountNumber();
            if (line.find(token) == std::string::npos) {
                continue;
            }
        }
        auditLines_.push_back(line);
    }
    const int maxScroll = std::max(0, static_cast<int>(auditLines_.size()) - 14);
    auditScrollOffset_ = std::clamp(auditScrollOffset_, 0, maxScroll);
}

void ATMWindow::rebuildInteractiveLayout() {
    buttons_.clear();
    nextButtonId_ = 1;
    hideAllInputs();

    const float sideW = static_cast<float>(kSidebarWidth);
    const float contentX = sideW + 28.0f;
    const float contentW = std::max(500.0f, static_cast<float>(clientWidth_) - sideW - 56.0f);
    const float contentY = 122.0f;
    const float contentH = std::max(420.0f, static_cast<float>(clientHeight_) - contentY - 24.0f);

    // 1. Sidebar Navigation Buttons
    float navY = activeAccount_ ? 210.0f : 118.0f;
    const float navX = 18.0f;
    const float navW = sideW - 36.0f;
    const float navH = 42.0f;
    const float navGap = 8.0f;

    if (!activeAccount_) {
        addButton({navX, navY, navW, navH}, L"ATM Sign In", ButtonStyle::Nav,
                  [this] { setPage(Page::Login); }, currentPage_ == Page::Login);
        navY += navH + navGap;
        addButton({navX, navY, navW, navH}, L"Create Account", ButtonStyle::Nav,
                  [this] { setPage(Page::CreateAccount); }, currentPage_ == Page::CreateAccount);
        navY += navH + navGap;
        addButton({navX, navY, navW, navH}, L"Compare Accounts", ButtonStyle::Nav,
                  [this] { setPage(Page::CompareAccounts); }, currentPage_ == Page::CompareAccounts);
        navY += navH + navGap;
        addButton({navX, navY, navW, navH}, L"Admin Unlock", ButtonStyle::Nav,
                  [this] { setPage(Page::AdminUnlock); }, currentPage_ == Page::AdminUnlock);
        navY += navH + navGap;
        addButton({navX, navY, navW, navH}, L"Audit Log Viewer", ButtonStyle::Nav,
                  [this] {
                      auditFilter_ = AuditFilter::All;
                      auditScrollOffset_ = 0;
                      setPage(Page::AuditLog);
                  },
                  currentPage_ == Page::AuditLog);
    } else {
        addButton({navX, navY, navW, navH}, L"Overview & Details", ButtonStyle::Nav,
                  [this] { setPage(Page::Overview); }, currentPage_ == Page::Overview);
        navY += navH + navGap;
        addButton({navX, navY, navW, navH}, L"Deposit Funds", ButtonStyle::Nav,
                  [this] { setPage(Page::Deposit); }, currentPage_ == Page::Deposit);
        navY += navH + navGap;
        addButton({navX, navY, navW, navH}, L"Withdraw Funds", ButtonStyle::Nav,
                  [this] { setPage(Page::Withdraw); }, currentPage_ == Page::Withdraw);
        navY += navH + navGap;
        addButton({navX, navY, navW, navH}, L"Transfer Funds", ButtonStyle::Nav,
                  [this] { setPage(Page::Transfer); }, currentPage_ == Page::Transfer);
        navY += navH + navGap;
        addButton({navX, navY, navW, navH}, L"Mini-Statement", ButtonStyle::Nav,
                  [this] { setPage(Page::MiniStatement); }, currentPage_ == Page::MiniStatement);
        navY += navH + navGap;
        addButton({navX, navY, navW, navH}, L"Savings Interest", ButtonStyle::Nav,
                  [this] { setPage(Page::SavingsInterest); }, currentPage_ == Page::SavingsInterest);
        navY += navH + navGap;
        addButton({navX, navY, navW, navH}, L"Audit Log", ButtonStyle::Nav,
                  [this] {
                      auditScrollOffset_ = 0;
                      setPage(Page::AuditLog);
                  },
                  currentPage_ == Page::AuditLog);

        const float logoutY = static_cast<float>(clientHeight_) - 66.0f;
        addButton({navX, logoutY, navW, 44.0f}, L"Sign Out / Switch", ButtonStyle::Danger,
                  [this] { handleLogout(); });
    }

    // 2. Page-specific inputs & interactive controls
    switch (currentPage_) {
        case Page::Login: {
            const float gap = 22.0f;
            const float leftW = std::min(430.0f, contentW * 0.52f);
            const float rightX = contentX + leftW + gap;
            const float rightW = contentW - leftW - gap;

            // Left Card: Credentials + Sign In + Quick Demo Chips
            placeInput(input1_, {contentX + 24.0f, contentY + 96.0f, leftW - 48.0f, 44.0f},
                       L"Account Number", L"e.g. 1001 or 2001");
            placeInput(pinInput_, {contentX + 24.0f, contentY + 178.0f, leftW - 48.0f, 44.0f},
                       L"4-Digit Security PIN", L"Enter 4-digit PIN");

            addButton({contentX + 24.0f, contentY + 242.0f, leftW - 48.0f, 46.0f},
                      L"Sign In to ATM", ButtonStyle::Primary,
                      [this] { handleLoginSubmit(); });

            // Clickable demo account chips inside the bottom card on left
            float chipY = contentY + 356.0f;
            const auto& accounts = atm_.getAccounts();
            const std::size_t maxDemo = std::min<std::size_t>(accounts.size(), 3);
            for (std::size_t i = 0; i < maxDemo; ++i) {
                const auto& acc = *accounts[i];
                const std::string accNum = acc.getAccountNumber();
                const std::string label = "#" + accNum + "  " + acc.getAccountType() +
                                          "  (" + acc.getAccountHolderName() + ")  |  PIN: " + acc.getPin() +
                                          (acc.isLocked() ? "  [LOCKED]" : "");
                addButton({contentX + 24.0f, chipY, leftW - 48.0f, 38.0f},
                          theme::toWide(label), ButtonStyle::Chip,
                          [this, accNum] {
                              setEditText(input1_.hwnd, accNum);
                              clearPinDigits();
                              SetFocus(pinInput_.hwnd);
                              setToast(ToastLevel::Info,
                                       "Account #" + accNum + " selected. Enter PIN via keyboard or keypad.");
                          });
                chipY += 46.0f;
            }

            // Right Card: Interactive Numeric PIN Keypad
            const float padInnerX = rightX + 28.0f;
            const float padInnerW = rightW - 56.0f;
            const float keyGap = 12.0f;
            const float keyW = (padInnerW - keyGap * 2.0f) / 3.0f;
            const float keyH = 62.0f;
            const float padStartY = contentY + 150.0f;

            const char digits[9] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
            for (int i = 0; i < 9; ++i) {
                const int row = i / 3;
                const int col = i % 3;
                const float bx = padInnerX + col * (keyW + keyGap);
                const float by = padStartY + row * (keyH + keyGap);
                const char d = digits[i];
                addButton({bx, by, keyW, keyH}, std::wstring(1, static_cast<wchar_t>(d)),
                          ButtonStyle::Keypad, [this, d] { appendPinDigit(d); });
            }

            const float row3Y = padStartY + 3.0f * (keyH + keyGap);
            addButton({padInnerX, row3Y, keyW, keyH}, L"CLR", ButtonStyle::Secondary,
                      [this] { clearPinDigits(); });
            addButton({padInnerX + (keyW + keyGap), row3Y, keyW, keyH}, L"0", ButtonStyle::Keypad,
                      [this] { appendPinDigit('0'); });
            addButton({padInnerX + 2.0f * (keyW + keyGap), row3Y, keyW, keyH}, L"DEL", ButtonStyle::Secondary,
                      [this] { backspacePinDigit(); });
            break;
        }

        case Page::CreateAccount: {
            const float cardW = std::min(680.0f, contentW);
            const float fieldW = (cardW - 72.0f) / 2.0f;
            const float col1X = contentX + 24.0f;
            const float col2X = col1X + fieldW + 24.0f;

            addButton({col1X, contentY + 86.0f, fieldW, 46.0f},
                      L"Savings Account (500 EGP Min / 5% Int)",
                      createSavingsSelected_ ? ButtonStyle::Cyan : ButtonStyle::Secondary,
                      [this] {
                          createSavingsSelected_ = true;
                          rebuildInteractiveLayout();
                          InvalidateRect(hwnd_, nullptr, FALSE);
                      },
                      createSavingsSelected_);

            addButton({col2X, contentY + 86.0f, fieldW, 46.0f},
                      L"Checking Account (1,000 EGP Overdraft)",
                      !createSavingsSelected_ ? ButtonStyle::Cyan : ButtonStyle::Secondary,
                      [this] {
                          createSavingsSelected_ = false;
                          rebuildInteractiveLayout();
                          InvalidateRect(hwnd_, nullptr, FALSE);
                      },
                      !createSavingsSelected_);

            placeInput(input1_, {col1X, contentY + 206.0f, fieldW, 44.0f},
                       L"New Account Number (3-12 digits)", L"e.g. 3001");
            placeInput(input2_, {col2X, contentY + 206.0f, fieldW, 44.0f},
                       L"Account Holder Full Name", L"e.g. Mariam Adel");
            placeInput(pinInput_, {col1X, contentY + 292.0f, fieldW, 44.0f},
                       L"Set 4-Digit PIN", L"4 digits");
            placeInput(input3_, {col2X, contentY + 292.0f, fieldW, 44.0f},
                       L"Initial Deposit (EGP)", createSavingsSelected_ ? L"Min 500.00" : L"0.00 or more");

            addButton({col1X, contentY + 366.0f, cardW - 48.0f, 48.0f},
                      createSavingsSelected_ ? L"Open Savings Account" : L"Open Checking Account",
                      ButtonStyle::Primary, [this] { handleCreateAccountSubmit(); });
            break;
        }

        case Page::CompareAccounts: {
            const float fieldW = (contentW - 96.0f) / 2.0f;
            const float col1X = contentX + 24.0f;
            const float col2X = col1X + fieldW + 24.0f;

            placeInput(input1_, {col1X, contentY + 92.0f, fieldW, 44.0f},
                       L"First Account Number", L"e.g. 1001");
            placeInput(input2_, {col2X, contentY + 92.0f, fieldW, 44.0f},
                       L"Second Account Number", L"e.g. 2001");

            addButton({col1X, contentY + 158.0f, 240.0f, 44.0f},
                      L"Compare Accounts (== / <)", ButtonStyle::Primary,
                      [this] { handleCompareSubmit(); });
            break;
        }

        case Page::AdminUnlock: {
            const float cardW = std::min(620.0f, contentW);
            const float innerX = contentX + 24.0f;
            const float innerW = cardW - 48.0f;

            placeInput(input1_, {innerX, contentY + 96.0f, innerW, 44.0f},
                       L"Locked Account Number", L"e.g. 1001");
            placeInput(pinInput_, {innerX, contentY + 180.0f, innerW, 44.0f},
                       L"Administrator Master PIN (Default: 9999)", L"Enter Admin PIN");

            addButton({innerX, contentY + 248.0f, innerW, 46.0f},
                      L"Unlock Account", ButtonStyle::Primary,
                      [this] { handleAdminUnlockSubmit(); });

            // Locked accounts quick-select chips
            float chipX = innerX;
            float chipY = contentY + 362.0f;
            for (const auto& accPtr : atm_.getAccounts()) {
                if (!accPtr->isLocked()) {
                    continue;
                }
                const std::string accNum = accPtr->getAccountNumber();
                const std::wstring label = theme::toWide("#" + accNum + " (" + accPtr->getAccountHolderName() + ")");
                const float chipW = 210.0f;
                if (chipX + chipW > innerX + innerW) {
                    chipX = innerX;
                    chipY += 44.0f;
                }
                addButton({chipX, chipY, chipW, 36.0f}, label, ButtonStyle::Chip,
                          [this, accNum] {
                              setEditText(input1_.hwnd, accNum);
                              SetFocus(pinInput_.hwnd);
                          });
                chipX += chipW + 10.0f;
            }
            break;
        }

        case Page::Overview: {
            // Quick action bar under hero card
            const float qaY = contentY + 186.0f;
            const float qaGap = 14.0f;
            const float qaW = (contentW - qaGap * 3.0f) / 4.0f;
            addButton({contentX, qaY, qaW, 44.0f}, L"+ Deposit", ButtonStyle::Primary,
                      [this] { setPage(Page::Deposit); });
            addButton({contentX + (qaW + qaGap), qaY, qaW, 44.0f}, L"- Withdraw", ButtonStyle::Cyan,
                      [this] { setPage(Page::Withdraw); });
            addButton({contentX + 2.0f * (qaW + qaGap), qaY, qaW, 44.0f}, L"-> Transfer", ButtonStyle::Secondary,
                      [this] { setPage(Page::Transfer); });
            addButton({contentX + 3.0f * (qaW + qaGap), qaY, qaW, 44.0f}, L"Full Statement", ButtonStyle::Secondary,
                      [this] { setPage(Page::MiniStatement); });
            break;
        }

        case Page::Deposit: {
            const float cardW = std::min(660.0f, contentW);
            const float innerX = contentX + 24.0f;
            const float innerW = cardW - 48.0f;

            placeInput(input1_, {innerX, contentY + 132.0f, innerW, 46.0f},
                       L"Deposit Amount (EGP)", L"Enter positive amount e.g. 500.00");

            const int presets[] = {100, 200, 500, 1000, 5000};
            const float chipGap = 10.0f;
            const float chipW = (innerW - chipGap * 4.0f) / 5.0f;
            for (int i = 0; i < 5; ++i) {
                const int val = presets[i];
                addButton({innerX + i * (chipW + chipGap), contentY + 206.0f, chipW, 38.0f},
                          theme::toWide("+" + std::to_string(val) + " EGP"),
                          ButtonStyle::Chip,
                          [this, val] {
                              setEditText(input1_.hwnd, std::to_string(val));
                              SetFocus(input1_.hwnd);
                          });
            }

            addButton({innerX, contentY + 272.0f, innerW, 48.0f},
                      L"Confirm Cash Deposit", ButtonStyle::Primary,
                      [this] { handleDepositSubmit(); });
            break;
        }

        case Page::Withdraw: {
            const float cardW = std::min(660.0f, contentW);
            const float innerX = contentX + 24.0f;
            const float innerW = cardW - 48.0f;

            placeInput(input1_, {innerX, contentY + 150.0f, innerW, 46.0f},
                       L"Withdrawal Amount (EGP)", L"Enter positive amount e.g. 200.00");

            const int presets[] = {100, 200, 500, 1000, 2000};
            const float chipGap = 10.0f;
            const float chipW = (innerW - chipGap * 4.0f) / 5.0f;
            for (int i = 0; i < 5; ++i) {
                const int val = presets[i];
                addButton({innerX + i * (chipW + chipGap), contentY + 224.0f, chipW, 38.0f},
                          theme::toWide(std::to_string(val) + " EGP"),
                          ButtonStyle::Chip,
                          [this, val] {
                              setEditText(input1_.hwnd, std::to_string(val));
                              SetFocus(input1_.hwnd);
                          });
            }

            addButton({innerX, contentY + 290.0f, innerW, 48.0f},
                      L"Confirm Cash Withdrawal", ButtonStyle::Cyan,
                      [this] { handleWithdrawSubmit(); });
            break;
        }

        case Page::Transfer: {
            const float cardW = std::min(680.0f, contentW);
            const float innerX = contentX + 24.0f;
            const float innerW = cardW - 48.0f;

            placeInput(input1_, {innerX, contentY + 126.0f, innerW, 44.0f},
                       L"Destination Account Number", L"e.g. 2001");
            placeInput(input2_, {innerX, contentY + 210.0f, innerW, 44.0f},
                       L"Transfer Amount (EGP)", L"Enter positive amount e.g. 250.00");

            const int presets[] = {100, 250, 500, 1000};
            const float chipGap = 10.0f;
            const float chipW = (innerW - chipGap * 3.0f) / 4.0f;
            for (int i = 0; i < 4; ++i) {
                const int val = presets[i];
                addButton({innerX + i * (chipW + chipGap), contentY + 272.0f, chipW, 36.0f},
                          theme::toWide(std::to_string(val) + " EGP"),
                          ButtonStyle::Chip,
                          [this, val] {
                              setEditText(input2_.hwnd, std::to_string(val));
                              SetFocus(input2_.hwnd);
                          });
            }

            addButton({innerX, contentY + 328.0f, innerW, 46.0f},
                      L"Execute Transfer", ButtonStyle::Primary,
                      [this] { handleTransferSubmit(); });

            // Quick destination account pills
            if (activeAccount_) {
                float destX = innerX;
                const float destY = contentY + 414.0f;
                int shown = 0;
                for (const auto& accPtr : atm_.getAccounts()) {
                    if (*accPtr == *activeAccount_ || shown >= 3) {
                        continue;
                    }
                    const std::string targetNum = accPtr->getAccountNumber();
                    const std::string label = "#" + targetNum + " (" + accPtr->getAccountHolderName() + ")";
                    const float pillW = (innerW - 20.0f) / 3.0f;
                    addButton({destX, destY, pillW, 36.0f}, theme::toWide(label), ButtonStyle::Chip,
                              [this, targetNum] {
                                  setEditText(input1_.hwnd, targetNum);
                                  SetFocus(input2_.hwnd);
                              });
                    destX += pillW + 10.0f;
                    ++shown;
                }
            }
            break;
        }

        case Page::MiniStatement: {
            addButton({contentX + contentW - 140.0f, contentY + 14.0f, 120.0f, 34.0f},
                      L"Refresh", ButtonStyle::Secondary,
                      [this] { InvalidateRect(hwnd_, nullptr, FALSE); });
            break;
        }

        case Page::SavingsInterest: {
            if (activeAccount_ && dynamic_cast<bank::SavingsAccount*>(activeAccount_)) {
                const float cardGap = 20.0f;
                const float halfW = (contentW - cardGap) / 2.0f;
                addButton({contentX + 24.0f, contentY + 258.0f, halfW - 48.0f, 44.0f},
                          L"Apply Monthly Interest (1/12 yr)", ButtonStyle::Cyan,
                          [this] { handleApplyInterest(1.0 / 12.0, "Monthly"); });
                addButton({contentX + halfW + cardGap + 24.0f, contentY + 258.0f, halfW - 48.0f, 44.0f},
                          L"Apply Annual Interest (1 yr)", ButtonStyle::Primary,
                          [this] { handleApplyInterest(1.0, "Annual"); });
            }
            break;
        }

        case Page::AuditLog: {
            float fx = contentX + 18.0f;
            const float fy = contentY + 16.0f;
            addButton({fx, fy, 110.0f, 34.0f}, L"All Events",
                      auditFilter_ == AuditFilter::All ? ButtonStyle::Cyan : ButtonStyle::Secondary,
                      [this] {
                          auditFilter_ = AuditFilter::All;
                          auditScrollOffset_ = 0;
                          refreshAuditLines();
                          rebuildInteractiveLayout();
                          InvalidateRect(hwnd_, nullptr, FALSE);
                      },
                      auditFilter_ == AuditFilter::All);
            fx += 120.0f;

            addButton({fx, fy, 116.0f, 34.0f}, L"Failed Only",
                      auditFilter_ == AuditFilter::FailedOnly ? ButtonStyle::Danger : ButtonStyle::Secondary,
                      [this] {
                          auditFilter_ = AuditFilter::FailedOnly;
                          auditScrollOffset_ = 0;
                          refreshAuditLines();
                          rebuildInteractiveLayout();
                          InvalidateRect(hwnd_, nullptr, FALSE);
                      },
                      auditFilter_ == AuditFilter::FailedOnly);
            fx += 126.0f;

            if (activeAccount_) {
                addButton({fx, fy, 146.0f, 34.0f}, L"Current Account",
                          auditFilter_ == AuditFilter::CurrentAccount ? ButtonStyle::Cyan : ButtonStyle::Secondary,
                          [this] {
                              auditFilter_ = AuditFilter::CurrentAccount;
                              auditScrollOffset_ = 0;
                              refreshAuditLines();
                              rebuildInteractiveLayout();
                              InvalidateRect(hwnd_, nullptr, FALSE);
                          },
                          auditFilter_ == AuditFilter::CurrentAccount);
            }

            addButton({contentX + contentW - 266.0f, fy, 74.0f, 34.0f}, L"Up", ButtonStyle::Secondary,
                      [this] {
                          auditScrollOffset_ = std::max(0, auditScrollOffset_ - 5);
                          InvalidateRect(hwnd_, nullptr, FALSE);
                      });
            addButton({contentX + contentW - 184.0f, fy, 74.0f, 34.0f}, L"Down", ButtonStyle::Secondary,
                      [this] {
                          const int maxScroll = std::max(0, static_cast<int>(auditLines_.size()) - 14);
                          auditScrollOffset_ = std::min(maxScroll, auditScrollOffset_ + 5);
                          InvalidateRect(hwnd_, nullptr, FALSE);
                      });
            addButton({contentX + contentW - 102.0f, fy, 84.0f, 34.0f}, L"Refresh", ButtonStyle::Primary,
                      [this] {
                          refreshAuditLines();
                          InvalidateRect(hwnd_, nullptr, FALSE);
                      });
            (void)contentH;
            break;
        }
    }
}

void ATMWindow::submitCurrentPage() {
    switch (currentPage_) {
        case Page::Login:           handleLoginSubmit(); break;
        case Page::CreateAccount:   handleCreateAccountSubmit(); break;
        case Page::CompareAccounts: handleCompareSubmit(); break;
        case Page::AdminUnlock:     handleAdminUnlockSubmit(); break;
        case Page::Deposit:         handleDepositSubmit(); break;
        case Page::Withdraw:        handleWithdrawSubmit(); break;
        case Page::Transfer:        handleTransferSubmit(); break;
        default:                    break;
    }
}

void ATMWindow::handleLoginSubmit() {
    const std::string accNum = getEditText(input1_.hwnd);
    const std::string pin = getEditText(pinInput_.hwnd);

    if (accNum.empty()) {
        setToast(ToastLevel::Error, "Please enter an Account Number.");
        SetFocus(input1_.hwnd);
        return;
    }

    try {
        bank::Account& authenticated = atm_.login(accNum, pin);
        activeAccount_ = &authenticated;
        setPage(Page::Overview, false);
        setToast(ToastLevel::Success,
                 "Welcome back, " + authenticated.getAccountHolderName() +
                 "! Signed in to #" + authenticated.getAccountNumber() + ".");
    } catch (const bank::AccountLockedException& ex) {
        clearPinDigits();
        rebuildInteractiveLayout(); // Refresh LOCKED badges on demo chips
        setToast(ToastLevel::Error, ex.what());
    } catch (const bank::BankException& ex) {
        clearPinDigits();
        setToast(ToastLevel::Error, ex.what());
        SetFocus(pinInput_.hwnd);
    }
}

void ATMWindow::handleCreateAccountSubmit() {
    const std::string accNum = getEditText(input1_.hwnd);
    const std::string holder = getEditText(input2_.hwnd);
    const std::string pin = getEditText(pinInput_.hwnd);
    const std::string initialStr = getEditText(input3_.hwnd);

    double initialDeposit = 0.0;
    try {
        initialDeposit = createSavingsSelected_
            ? bank::utils::parsePositiveAmount(initialStr)
            : bank::utils::parseDoubleStrict(initialStr);
    } catch (const bank::BankException& ex) {
        atm_.getAuditLogger().log("CREATE_ACCOUNT", accNum, false, ex.what());
        setToast(ToastLevel::Error, ex.what());
        return;
    }

    try {
        bank::Account& created = createSavingsSelected_
            ? atm_.createSavingsAccount(accNum, holder, pin, initialDeposit)
            : atm_.createCheckingAccount(accNum, holder, pin, initialDeposit);

        const std::string summary = formatAccountSummary(created);
        clearInputs();
        setToast(ToastLevel::Success, "Account created: " + summary);
    } catch (const bank::BankException& ex) {
        setToast(ToastLevel::Error, ex.what());
    }
}

void ATMWindow::handleCompareSubmit() {
    const std::string firstAcc = getEditText(input1_.hwnd);
    const std::string secondAcc = getEditText(input2_.hwnd);

    try {
        compareReport_ = atm_.compareAccounts(firstAcc, secondAcc);
        atm_.getAuditLogger().log("COMPARE_ACCOUNTS", firstAcc + " vs " + secondAcc, true,
                                  "Compared accounts via GUI.");
        setToast(ToastLevel::Success, "Account comparison completed using operator== and operator<.");
    } catch (const bank::BankException& ex) {
        compareReport_.clear();
        atm_.getAuditLogger().log("COMPARE_ACCOUNTS", firstAcc + " vs " + secondAcc, false, ex.what());
        setToast(ToastLevel::Error, ex.what());
    }
}

void ATMWindow::handleAdminUnlockSubmit() {
    const std::string accNum = getEditText(input1_.hwnd);
    const std::string adminPin = getEditText(pinInput_.hwnd);

    try {
        atm_.unlockAccount(accNum, adminPin);
        clearInputs();
        rebuildInteractiveLayout();
        setToast(ToastLevel::Success, "Account #" + accNum + " has been unlocked and reset.");
    } catch (const bank::BankException& ex) {
        setEditText(pinInput_.hwnd, "");
        setToast(ToastLevel::Error, ex.what());
    }
}

void ATMWindow::handleDepositSubmit() {
    if (!activeAccount_) {
        return;
    }
    const std::string amountStr = getEditText(input1_.hwnd);
    double amount = 0.0;
    try {
        amount = bank::utils::parsePositiveAmount(amountStr);
    } catch (const bank::BankException& ex) {
        atm_.getAuditLogger().log("DEPOSIT", activeAccount_->getAccountNumber(), false, ex.what());
        setToast(ToastLevel::Error, ex.what());
        return;
    }

    try {
        atm_.deposit(*activeAccount_, amount);
        setEditText(input1_.hwnd, "");
        setToast(ToastLevel::Success,
                 "Deposited " + bank::utils::formatCurrency(amount) +
                 " | New Balance: " + bank::utils::formatCurrency(activeAccount_->getBalance()));
    } catch (const bank::BankException& ex) {
        setToast(ToastLevel::Error, ex.what());
    }
}

void ATMWindow::handleWithdrawSubmit() {
    if (!activeAccount_) {
        return;
    }
    const std::string amountStr = getEditText(input1_.hwnd);
    double amount = 0.0;
    try {
        amount = bank::utils::parsePositiveAmount(amountStr);
    } catch (const bank::BankException& ex) {
        atm_.getAuditLogger().log("WITHDRAW", activeAccount_->getAccountNumber(), false, ex.what());
        setToast(ToastLevel::Error, ex.what());
        return;
    }

    try {
        atm_.withdraw(*activeAccount_, amount);
        setEditText(input1_.hwnd, "");

        double fee = 0.0;
        if (auto* checking = dynamic_cast<bank::CheckingAccount*>(activeAccount_)) {
            fee = checking->getLastFeeCharged();
        }
        if (fee > 0.0) {
            setToast(ToastLevel::Warning,
                     "Withdrew " + bank::utils::formatCurrency(amount) +
                     " (Overdraft fee " + bank::utils::formatCurrency(fee) +
                     " charged) | New Balance: " + bank::utils::formatCurrency(activeAccount_->getBalance()));
        } else {
            setToast(ToastLevel::Success,
                     "Withdrew " + bank::utils::formatCurrency(amount) +
                     " | New Balance: " + bank::utils::formatCurrency(activeAccount_->getBalance()));
        }
    } catch (const bank::BankException& ex) {
        setToast(ToastLevel::Error, ex.what());
    }
}

void ATMWindow::handleTransferSubmit() {
    if (!activeAccount_) {
        return;
    }
    const std::string targetAcc = getEditText(input1_.hwnd);
    const std::string amountStr = getEditText(input2_.hwnd);
    double amount = 0.0;
    try {
        amount = bank::utils::parsePositiveAmount(amountStr);
    } catch (const bank::BankException& ex) {
        atm_.getAuditLogger().log("TRANSFER", activeAccount_->getAccountNumber(), false, ex.what());
        setToast(ToastLevel::Error, ex.what());
        return;
    }

    try {
        atm_.transfer(*activeAccount_, targetAcc, amount);
        setEditText(input2_.hwnd, "");

        double fee = 0.0;
        if (auto* checking = dynamic_cast<bank::CheckingAccount*>(activeAccount_)) {
            fee = checking->getLastFeeCharged();
        }
        if (fee > 0.0) {
            setToast(ToastLevel::Warning,
                     "Transferred " + bank::utils::formatCurrency(amount) + " to #" + targetAcc +
                     " (Overdraft fee " + bank::utils::formatCurrency(fee) +
                     " applied) | New Balance: " + bank::utils::formatCurrency(activeAccount_->getBalance()));
        } else {
            setToast(ToastLevel::Success,
                     "Transferred " + bank::utils::formatCurrency(amount) + " to #" + targetAcc +
                     " | New Balance: " + bank::utils::formatCurrency(activeAccount_->getBalance()));
        }
    } catch (const bank::BankException& ex) {
        setToast(ToastLevel::Error, ex.what());
    }
}

void ATMWindow::handleApplyInterest(double fractionOfYear, const std::string& periodName) {
    auto* savings = dynamic_cast<bank::SavingsAccount*>(activeAccount_);
    if (!savings) {
        setToast(ToastLevel::Info, "Interest calculation applies to Savings Accounts only.");
        return;
    }
    try {
        const double earned = atm_.applySavingsInterest(*savings, fractionOfYear);
        setToast(ToastLevel::Success,
                 periodName + " interest credited: " + bank::utils::formatCurrency(earned) +
                 " | New Balance: " + bank::utils::formatCurrency(savings->getBalance()));
    } catch (const bank::BankException& ex) {
        setToast(ToastLevel::Error, ex.what());
    }
}

void ATMWindow::handleLogout() {
    if (!activeAccount_) {
        return;
    }
    const std::string accNum = activeAccount_->getAccountNumber();
    atm_.logout(*activeAccount_);
    activeAccount_ = nullptr;
    auditFilter_ = AuditFilter::All;
    setPage(Page::Login, false);
    setToast(ToastLevel::Info, "Signed out of account #" + accNum + ". Ready for next session.");
}

// ============================================================================
// Rendering (Double-Buffered GDI+)
// ============================================================================

void ATMWindow::paint(HDC hdc) {
    const int w = clientWidth_;
    const int h = clientHeight_;
    if (w <= 0 || h <= 0) {
        return;
    }

    HDC memDc = CreateCompatibleDC(hdc);
    HBITMAP memBmp = CreateCompatibleBitmap(hdc, w, h);
    HGDIOBJ oldBmp = SelectObject(memDc, memBmp);

    {
        Gdiplus::Graphics g(memDc);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        g.SetTextRenderingHint(Gdiplus::TextRenderingHintClearTypeGridFit);

        // Background canvas
        Gdiplus::SolidBrush bgBrush(theme::BgCanvas());
        g.FillRectangle(&bgBrush, 0, 0, w, h);

        const float sideW = static_cast<float>(kSidebarWidth);
        const float contentX = sideW + 28.0f;
        const float contentW = std::max(500.0f, static_cast<float>(w) - sideW - 56.0f);
        const float contentY = 122.0f;
        const float contentH = std::max(420.0f, static_cast<float>(h) - contentY - 24.0f);

        drawSidebar(g, sideW, static_cast<float>(h));
        drawHeaderAndToast(g, contentX, contentW);
        drawPageContent(g, contentX, contentY, contentW, contentH);
        drawInputBoxes(g);
        drawButtons(g);
    }

    BitBlt(hdc, 0, 0, w, h, memDc, 0, 0, SRCCOPY);
    SelectObject(memDc, oldBmp);
    DeleteObject(memBmp);
    DeleteDC(memDc);
}

void ATMWindow::drawSidebar(Gdiplus::Graphics& g, float width, float height) {
    Gdiplus::SolidBrush sideBrush(theme::BgSidebar());
    g.FillRectangle(&sideBrush, 0.0f, 0.0f, width, height);

    Gdiplus::Pen divPen(theme::BorderSubtle(), 1.0f);
    g.DrawLine(&divPen, width - 1.0f, 0.0f, width - 1.0f, height);

    // Brand Badge
    theme::fillRoundedRect(g, {18.0f, 20.0f, 40.0f, 40.0f}, 10.0f, theme::AccentEmerald());
    theme::drawText(g, L"EGP", {18.0f, 20.0f, 40.0f, 40.0f}, 13.0f,
                    theme::BgCanvas(), true, Gdiplus::StringAlignmentCenter, Gdiplus::StringAlignmentCenter);

    theme::drawText(g, L"NEO BANK", {68.0f, 20.0f, width - 80.0f, 22.0f},
                    16.0f, theme::TextPrimary(), true);
    theme::drawText(g, L"ATM Simulator C++17", {68.0f, 42.0f, width - 80.0f, 18.0f},
                    11.5f, theme::TextSecondary(), false);

    if (activeAccount_) {
        const Gdiplus::RectF profileRect(18.0f, 78.0f, width - 36.0f, 114.0f);
        theme::drawCard(g, profileRect, 12.0f, theme::BgCard(), theme::BorderSubtle());

        const bool isSavings = (activeAccount_->getAccountType() == "Savings");
        const Gdiplus::Color badgeColor = isSavings ? theme::AccentEmerald() : theme::AccentCyan();
        theme::fillRoundedRect(g, {30.0f, 90.0f, 82.0f, 22.0f}, 6.0f,
                               Gdiplus::Color(45, badgeColor.GetR(), badgeColor.GetG(), badgeColor.GetB()));
        theme::drawText(g, theme::toWide(activeAccount_->getAccountType()),
                        {30.0f, 90.0f, 82.0f, 22.0f}, 11.0f, badgeColor, true,
                        Gdiplus::StringAlignmentCenter);

        theme::drawText(g, theme::toWide("#" + activeAccount_->getAccountNumber()),
                        {118.0f, 90.0f, width - 144.0f, 22.0f}, 12.0f, theme::TextSecondary(), true,
                        Gdiplus::StringAlignmentFar);

        theme::drawText(g, theme::toWide(activeAccount_->getAccountHolderName()),
                        {30.0f, 120.0f, width - 60.0f, 24.0f}, 14.5f, theme::TextPrimary(), true);

        const Gdiplus::Color balColor = activeAccount_->getBalance() < 0.0
            ? theme::AccentDanger()
            : theme::AccentEmerald();
        theme::drawText(g, theme::toWide(bank::utils::formatCurrency(activeAccount_->getBalance())),
                        {30.0f, 148.0f, width - 60.0f, 28.0f}, 16.5f, balColor, true);
    } else {
        theme::drawText(g, L"PRE-LOGIN MENU", {22.0f, 86.0f, width - 44.0f, 20.0f},
                        11.0f, theme::TextMuted(), true);

        const Gdiplus::RectF infoRect(18.0f, height - 118.0f, width - 36.0f, 96.0f);
        theme::drawCard(g, infoRect, 10.0f, theme::BgCard(), theme::BorderSubtle());
        theme::drawText(g, L"Shared Data Engine", {30.0f, height - 108.0f, width - 60.0f, 20.0f},
                        12.0f, theme::AccentCyan(), true);
        theme::drawText(g, L"Synced live with accounts.txt,\ntransactions.txt & audit.txt.",
                        {30.0f, height - 84.0f, width - 60.0f, 48.0f},
                        11.5f, theme::TextSecondary(), false,
                        Gdiplus::StringAlignmentNear, Gdiplus::StringAlignmentNear);
    }
}

void ATMWindow::drawHeaderAndToast(Gdiplus::Graphics& g, float contentX, float contentW) {
    std::wstring title = L"ATM Terminal";
    std::wstring subtitle = L"Secure PIN authentication & real-time audit logging";

    switch (currentPage_) {
        case Page::Login:
            title = L"Welcome to Neo Bank ATM";
            subtitle = L"Authenticate with your Account Number and 4-digit PIN (locks after 3 wrong tries)";
            break;
        case Page::CreateAccount:
            title = L"Open New Bank Account";
            subtitle = L"Create a Savings (500 EGP min, 5% interest) or Checking (1,000 EGP overdraft) account";
            break;
        case Page::CompareAccounts:
            title = L"Compare Two Accounts (== / <)";
            subtitle = L"Demonstrates operator<< formatting, operator== identity, and operator< balance checks";
            break;
        case Page::AdminUnlock:
            title = L"Administrator Account Unlock";
            subtitle = L"Reset failed PIN attempts and restore locked accounts using the Master Admin PIN";
            break;
        case Page::Overview:
            title = L"Account Overview & Details";
            subtitle = L"Polymorphic account summary, live balance, and recent activity";
            break;
        case Page::Deposit:
            title = L"Deposit Funds";
            subtitle = L"Instant cash deposit credited to your active account balance";
            break;
        case Page::Withdraw:
            title = L"Withdraw Funds";
            subtitle = L"Enforces Savings minimum balance or Checking overdraft rules automatically";
            break;
        case Page::Transfer:
            title = L"Transfer Between Accounts";
            subtitle = L"Atomic account-to-account transfer with self-transfer protection (operator==)";
            break;
        case Page::MiniStatement:
            title = L"Mini-Statement";
            subtitle = L"Persisted account ledger (last 10 transactions from transactions.txt)";
            break;
        case Page::SavingsInterest:
            title = L"Savings Interest Calculator";
            subtitle = L"Preview and apply projected monthly or annual compound interest";
            break;
        case Page::AuditLog:
            title = L"Security & Audit Log (audit.txt)";
            subtitle = L"Timestamped record of every successful and failed ATM operation";
            break;
    }

    theme::drawText(g, title, {contentX, 18.0f, contentW, 30.0f}, 22.0f, theme::TextPrimary(), true);
    theme::drawText(g, subtitle, {contentX, 48.0f, contentW, 20.0f}, 12.5f, theme::TextSecondary(), false);

    // Toast / Status Banner
    if (toastLevel_ != ToastLevel::None && !toastMessage_.empty()) {
        Gdiplus::Color accent = theme::AccentCyan();
        Gdiplus::Color fill(40, 56, 189, 248);
        std::wstring tag = L"INFO";

        if (toastLevel_ == ToastLevel::Success) {
            accent = theme::AccentEmerald();
            fill = Gdiplus::Color(40, 16, 185, 129);
            tag = L"OK";
        } else if (toastLevel_ == ToastLevel::Warning) {
            accent = theme::AccentAmber();
            fill = Gdiplus::Color(42, 245, 158, 11);
            tag = L"WARN";
        } else if (toastLevel_ == ToastLevel::Error) {
            accent = theme::AccentDanger();
            fill = Gdiplus::Color(45, 239, 68, 68);
            tag = L"ERROR";
        }

        const Gdiplus::RectF banner(contentX, 74.0f, contentW, 36.0f);
        theme::drawCard(g, banner, 8.0f, fill, accent);
        theme::fillRoundedRect(g, {contentX + 8.0f, 81.0f, 54.0f, 22.0f}, 6.0f, accent);
        theme::drawText(g, tag, {contentX + 8.0f, 81.0f, 54.0f, 22.0f}, 11.0f, theme::BgCanvas(), true,
                        Gdiplus::StringAlignmentCenter);
        theme::drawText(g, theme::toWide(toastMessage_),
                        {contentX + 72.0f, 74.0f, contentW - 84.0f, 36.0f},
                        12.5f, theme::TextPrimary(), false);
    }
}

void ATMWindow::drawPageContent(Gdiplus::Graphics& g, float x, float y, float w, float h) {
    switch (currentPage_) {
        case Page::Login:           drawLoginPage(g, x, y, w, h); break;
        case Page::CreateAccount:   drawCreateAccountPage(g, x, y, w, h); break;
        case Page::CompareAccounts: drawComparePage(g, x, y, w, h); break;
        case Page::AdminUnlock:     drawAdminUnlockPage(g, x, y, w, h); break;
        case Page::Overview:        drawOverviewPage(g, x, y, w, h); break;
        case Page::Deposit:         drawDepositPage(g, x, y, w, h); break;
        case Page::Withdraw:        drawWithdrawPage(g, x, y, w, h); break;
        case Page::Transfer:        drawTransferPage(g, x, y, w, h); break;
        case Page::MiniStatement:   drawMiniStatementPage(g, x, y, w, h); break;
        case Page::SavingsInterest: drawSavingsInterestPage(g, x, y, w, h); break;
        case Page::AuditLog:        drawAuditLogPage(g, x, y, w, h); break;
    }
}

void ATMWindow::drawLoginPage(Gdiplus::Graphics& g, float x, float y, float w, float h) {
    const float gap = 22.0f;
    const float leftW = std::min(430.0f, w * 0.52f);
    const float rightX = x + leftW + gap;
    const float rightW = w - leftW - gap;

    // Left Top Card: Sign In Form
    theme::drawCard(g, {x, y, leftW, 308.0f}, 14.0f);
    theme::drawText(g, L"Account Sign In", {x + 24.0f, y + 18.0f, leftW - 48.0f, 26.0f},
                    16.5f, theme::TextPrimary(), true);
    theme::drawText(g, L"Type directly or use the numeric PIN pad on the right.",
                    {x + 24.0f, y + 44.0f, leftW - 48.0f, 20.0f}, 12.0f, theme::TextSecondary());

    // Left Bottom Card: Demo Accounts Helper
    const float demoY = y + 322.0f;
    const float demoH = std::max(180.0f, h - 322.0f);
    theme::drawCard(g, {x, demoY, leftW, demoH}, 14.0f);
    theme::drawText(g, L"Quick Select Demo Accounts (Click to Fill)",
                    {x + 24.0f, demoY + 12.0f, leftW - 48.0f, 22.0f}, 13.0f, theme::AccentCyan(), true);

    // Right Card: Interactive PIN Keypad
    theme::drawCard(g, {rightX, y, rightW, std::min(502.0f, h)}, 14.0f);
    theme::drawText(g, L"Interactive PIN Pad", {rightX + 28.0f, y + 20.0f, rightW - 56.0f, 26.0f},
                    16.5f, theme::TextPrimary(), true);
    theme::drawText(g, L"Click digits to enter your masked 4-digit PIN",
                    {rightX + 28.0f, y + 46.0f, rightW - 56.0f, 20.0f}, 12.0f, theme::TextSecondary());

    // Visual 4-dot PIN indicator bar
    const std::string pinText = getEditText(pinInput_.hwnd);
    const float dotBarX = rightX + 28.0f;
    const float dotBarW = rightW - 56.0f;
    theme::drawCard(g, {dotBarX, y + 80.0f, dotBarW, 52.0f}, 10.0f, theme::BgInput(), theme::BorderSubtle());

    const float dotSize = 14.0f;
    const float dotGap = 24.0f;
    const float totalDotsW = 4.0f * dotSize + 3.0f * dotGap;
    const float startDotX = dotBarX + (dotBarW - totalDotsW) / 2.0f;
    const float dotY = y + 80.0f + (52.0f - dotSize) / 2.0f;

    for (int i = 0; i < 4; ++i) {
        const bool filled = static_cast<std::size_t>(i) < pinText.size();
        const Gdiplus::RectF dotRect(startDotX + i * (dotSize + dotGap), dotY, dotSize, dotSize);
        if (filled) {
            Gdiplus::SolidBrush fillBrush(theme::AccentEmerald());
            g.FillEllipse(&fillBrush, dotRect);
        } else {
            Gdiplus::Pen ringPen(theme::TextMuted(), 2.0f);
            g.DrawEllipse(&ringPen, dotRect);
        }
    }
}

void ATMWindow::drawCreateAccountPage(Gdiplus::Graphics& g, float x, float y, float w, float /*h*/) {
    const float cardW = std::min(680.0f, w);
    theme::drawCard(g, {x, y, cardW, 444.0f}, 14.0f);

    theme::drawText(g, L"1. Select Account Type", {x + 24.0f, y + 20.0f, cardW - 48.0f, 24.0f},
                    15.5f, theme::TextPrimary(), true);
    theme::drawText(g, L"Each derived class enforces distinct polymorphism rules during withdrawals.",
                    {x + 24.0f, y + 44.0f, cardW - 48.0f, 20.0f}, 12.0f, theme::TextSecondary());

    const std::wstring ruleText = createSavingsSelected_
        ? L"Savings Policy: Minimum balance floor of 500.00 EGP | 5.00% annual interest rate."
        : L"Checking Policy: Overdraft credit up to 1,000.00 EGP | 35.00 EGP flat overdraft fee.";
    theme::drawCard(g, {x + 24.0f, y + 144.0f, cardW - 48.0f, 34.0f}, 8.0f,
                    theme::BgCardAlt(), theme::BorderSubtle());
    theme::drawText(g, ruleText, {x + 36.0f, y + 144.0f, cardW - 72.0f, 34.0f},
                    12.0f, theme::AccentCyan(), false);
}

void ATMWindow::drawComparePage(Gdiplus::Graphics& g, float x, float y, float w, float h) {
    theme::drawCard(g, {x, y, w, 224.0f}, 14.0f);
    theme::drawText(g, L"Select Two Accounts to Compare", {x + 24.0f, y + 18.0f, w - 48.0f, 26.0f},
                    16.0f, theme::TextPrimary(), true);
    theme::drawText(g, L"Uses overloaded operator== (Account Number match) and operator< / > (Balance comparison).",
                    {x + 24.0f, y + 44.0f, w - 48.0f, 20.0f}, 12.0f, theme::TextSecondary());

    const float resY = y + 244.0f;
    const float resH = std::max(210.0f, h - 244.0f);
    theme::drawCard(g, {x, resY, w, resH}, 14.0f);
    theme::drawText(g, L"Comparison Result", {x + 24.0f, resY + 18.0f, w - 48.0f, 24.0f},
                    15.5f, theme::AccentCyan(), true);

    if (compareReport_.empty()) {
        theme::drawText(g, L"Enter two account numbers (e.g. 1001 and 2001) and click 'Compare Accounts'.",
                        {x + 24.0f, resY + 58.0f, w - 48.0f, 40.0f},
                        13.0f, theme::TextMuted(), false,
                        Gdiplus::StringAlignmentNear, Gdiplus::StringAlignmentNear);
    } else {
        std::istringstream iss(compareReport_);
        std::string line;
        float lineY = resY + 56.0f;
        while (std::getline(iss, line)) {
            const bool highlight = (line.find("Identity") != std::string::npos ||
                                    line.find("Balance") != std::string::npos);
            theme::drawCard(g, {x + 24.0f, lineY, w - 48.0f, 34.0f}, 8.0f,
                            highlight ? theme::BgCardAlt() : theme::BgInput(),
                            highlight ? theme::AccentEmerald() : theme::BorderSubtle());
            theme::drawText(g, theme::toWide(line), {x + 36.0f, lineY, w - 72.0f, 34.0f},
                            12.5f, highlight ? theme::TextPrimary() : theme::TextSecondary(), highlight);
            lineY += 42.0f;
        }
    }
}

void ATMWindow::drawAdminUnlockPage(Gdiplus::Graphics& g, float x, float y, float w, float h) {
    const float cardW = std::min(620.0f, w);
    theme::drawCard(g, {x, y, cardW, 316.0f}, 14.0f);
    theme::drawText(g, L"Unlock a Locked Account", {x + 24.0f, y + 18.0f, cardW - 48.0f, 26.0f},
                    16.0f, theme::TextPrimary(), true);
    theme::drawText(g, L"Accounts lock permanently across restarts after 3 wrong PIN attempts.",
                    {x + 24.0f, y + 44.0f, cardW - 48.0f, 20.0f}, 12.0f, theme::TextSecondary());

    const float listY = y + 332.0f;
    const float listH = std::max(140.0f, h - 332.0f);
    theme::drawCard(g, {x, listY, cardW, listH}, 14.0f);
    theme::drawText(g, L"Currently Locked Accounts", {x + 24.0f, listY + 12.0f, cardW - 48.0f, 22.0f},
                    13.5f, theme::AccentAmber(), true);

    bool anyLocked = false;
    for (const auto& accPtr : atm_.getAccounts()) {
        if (accPtr->isLocked()) {
            anyLocked = true;
            break;
        }
    }
    if (!anyLocked) {
        theme::drawText(g, L"No accounts are currently locked. All accounts are Active.",
                        {x + 24.0f, listY + 46.0f, cardW - 48.0f, 26.0f}, 13.0f, theme::AccentEmerald());
    }
}

void ATMWindow::drawOverviewPage(Gdiplus::Graphics& g, float x, float y, float w, float h) {
    if (!activeAccount_) {
        return;
    }

    // 1. Hero Balance Card
    const Gdiplus::RectF heroRect(x, y, w, 168.0f);
    theme::drawCard(g, heroRect, 14.0f, theme::BgCardAlt(), theme::BorderSubtle());

    const bool isSavings = (activeAccount_->getAccountType() == "Savings");
    const Gdiplus::Color typeAccent = isSavings ? theme::AccentEmerald() : theme::AccentCyan();

    theme::drawText(g, L"CURRENT AVAILABLE BALANCE", {x + 26.0f, y + 20.0f, 300.0f, 20.0f},
                    11.5f, theme::TextSecondary(), true);

    const Gdiplus::Color balanceColor = activeAccount_->getBalance() < 0.0
        ? theme::AccentDanger()
        : theme::TextPrimary();
    theme::drawText(g, theme::toWide(bank::utils::formatCurrency(activeAccount_->getBalance())),
                    {x + 24.0f, y + 42.0f, w - 220.0f, 52.0f}, 36.0f, balanceColor, true);

    // Status pill on top right
    theme::fillRoundedRect(g, {x + w - 134.0f, y + 22.0f, 108.0f, 28.0f}, 14.0f,
                           Gdiplus::Color(40, typeAccent.GetR(), typeAccent.GetG(), typeAccent.GetB()));
    theme::drawText(g, theme::toWide(activeAccount_->getAccountType() + " • Active"),
                    {x + w - 134.0f, y + 22.0f, 108.0f, 28.0f}, 11.5f, typeAccent, true,
                    Gdiplus::StringAlignmentCenter);

    // Polymorphic operator<< summary strip
    const std::string summary = formatAccountSummary(*activeAccount_);
    theme::drawCard(g, {x + 24.0f, y + 110.0f, w - 48.0f, 38.0f}, 8.0f,
                    theme::BgInput(), theme::BorderSubtle());
    theme::drawText(g, theme::toWide("operator<<  " + summary),
                    {x + 36.0f, y + 110.0f, w - 72.0f, 38.0f}, 12.0f, theme::AccentCyan(), false,
                    Gdiplus::StringAlignmentNear, Gdiplus::StringAlignmentCenter, L"Consolas");

    // 2. Bottom Grid: Left = Polymorphic Account Specs | Right = Recent Activity
    const float gridY = y + 248.0f;
    const float gridH = std::max(210.0f, h - 248.0f);
    const float leftW = std::min(310.0f, w * 0.36f);
    const float rightX = x + leftW + 18.0f;
    const float rightW = w - leftW - 18.0f;

    theme::drawCard(g, {x, gridY, leftW, gridH}, 14.0f);
    theme::drawText(g, L"Account Rules & Details", {x + 20.0f, gridY + 16.0f, leftW - 40.0f, 24.0f},
                    14.5f, theme::TextPrimary(), true);

    auto drawSpecRow = [&](float rowY, const std::wstring& k, const std::wstring& v,
                           const Gdiplus::Color& vColor = theme::TextPrimary()) {
        theme::drawText(g, k, {x + 20.0f, rowY, leftW * 0.50f, 22.0f}, 12.0f, theme::TextSecondary());
        theme::drawText(g, v, {x + leftW * 0.48f, rowY, leftW * 0.52f - 20.0f, 22.0f},
                        12.5f, vColor, true, Gdiplus::StringAlignmentFar);
    };

    float sy = gridY + 52.0f;
    drawSpecRow(sy, L"Account #", theme::toWide(activeAccount_->getAccountNumber()));
    sy += 30.0f;
    drawSpecRow(sy, L"Holder", theme::toWide(activeAccount_->getAccountHolderName()));
    sy += 30.0f;

    if (auto* sav = dynamic_cast<bank::SavingsAccount*>(activeAccount_)) {
        drawSpecRow(sy, L"Min Balance", theme::toWide(bank::utils::formatCurrency(sav->getMinimumBalance())),
                    theme::AccentAmber());
        sy += 30.0f;
        drawSpecRow(sy, L"Withdrawable", theme::toWide(bank::utils::formatCurrency(sav->getAvailableForWithdrawal())),
                    theme::AccentEmerald());
        sy += 30.0f;
        std::ostringstream rateOss;
        rateOss << std::fixed << std::setprecision(2) << (sav->getAnnualInterestRate() * 100.0) << "% / yr";
        drawSpecRow(sy, L"Interest Rate", theme::toWide(rateOss.str()), theme::AccentCyan());
    } else if (auto* chk = dynamic_cast<bank::CheckingAccount*>(activeAccount_)) {
        drawSpecRow(sy, L"Overdraft Limit", theme::toWide(bank::utils::formatCurrency(chk->getOverdraftLimit())),
                    theme::AccentCyan());
        sy += 30.0f;
        drawSpecRow(sy, L"Overdraft Fee", theme::toWide(bank::utils::formatCurrency(chk->getOverdraftFee())),
                    theme::AccentAmber());
        sy += 30.0f;
        drawSpecRow(sy, L"Available Funds", theme::toWide(bank::utils::formatCurrency(chk->getAvailableFunds())),
                    theme::AccentEmerald());
    }

    // Right: Recent Mini-Statement preview
    theme::drawCard(g, {rightX, gridY, rightW, gridH}, 14.0f);
    theme::drawText(g, L"Recent Transactions", {rightX + 20.0f, gridY + 16.0f, rightW - 40.0f, 24.0f},
                    14.5f, theme::TextPrimary(), true);

    const auto recent = atm_.getMiniStatement(activeAccount_->getAccountNumber(), 4);
    drawMiniStatementTable(g, {rightX + 16.0f, gridY + 48.0f, rightW - 32.0f, gridH - 60.0f}, recent, 4);
}

void ATMWindow::drawDepositPage(Gdiplus::Graphics& g, float x, float y, float w, float /*h*/) {
    if (!activeAccount_) {
        return;
    }
    const float cardW = std::min(660.0f, w);
    theme::drawCard(g, {x, y, cardW, 348.0f}, 14.0f);

    theme::drawCard(g, {x + 24.0f, y + 22.0f, cardW - 48.0f, 70.0f}, 10.0f,
                    theme::BgCardAlt(), theme::BorderSubtle());
    theme::drawText(g, L"Current Balance", {x + 40.0f, y + 32.0f, 200.0f, 18.0f},
                    11.5f, theme::TextSecondary());
    theme::drawText(g, theme::toWide(bank::utils::formatCurrency(activeAccount_->getBalance())),
                    {x + 40.0f, y + 52.0f, cardW - 80.0f, 30.0f}, 22.0f, theme::AccentEmerald(), true);

    theme::drawText(g, L"Quick Amount Presets", {x + 24.0f, y + 184.0f, cardW - 48.0f, 18.0f},
                    11.5f, theme::TextMuted(), true);
}

void ATMWindow::drawWithdrawPage(Gdiplus::Graphics& g, float x, float y, float w, float /*h*/) {
    if (!activeAccount_) {
        return;
    }
    const float cardW = std::min(660.0f, w);
    theme::drawCard(g, {x, y, cardW, 368.0f}, 14.0f);

    theme::drawCard(g, {x + 24.0f, y + 22.0f, cardW - 48.0f, 88.0f}, 10.0f,
                    theme::BgCardAlt(), theme::BorderSubtle());
    theme::drawText(g, L"Current Balance", {x + 40.0f, y + 30.0f, 200.0f, 18.0f},
                    11.5f, theme::TextSecondary());
    theme::drawText(g, theme::toWide(bank::utils::formatCurrency(activeAccount_->getBalance())),
                    {x + 40.0f, y + 48.0f, 280.0f, 28.0f}, 21.0f, theme::TextPrimary(), true);

    std::wstring policyLine;
    Gdiplus::Color policyColor = theme::AccentCyan();
    if (auto* sav = dynamic_cast<bank::SavingsAccount*>(activeAccount_)) {
        policyLine = theme::toWide("Max withdrawable now: " +
                                   bank::utils::formatCurrency(sav->getAvailableForWithdrawal()) +
                                   " (Min balance floor: " +
                                   bank::utils::formatCurrency(sav->getMinimumBalance()) + ")");
        policyColor = theme::AccentEmerald();
    } else if (auto* chk = dynamic_cast<bank::CheckingAccount*>(activeAccount_)) {
        policyLine = theme::toWide("Available incl. overdraft: " +
                                   bank::utils::formatCurrency(chk->getAvailableFunds()) +
                                   " | Flat overdraft fee: " +
                                   bank::utils::formatCurrency(chk->getOverdraftFee()));
        policyColor = theme::AccentAmber();
    }
    theme::drawText(g, policyLine, {x + 40.0f, y + 80.0f, cardW - 80.0f, 22.0f}, 12.0f, policyColor, false);

    theme::drawText(g, L"Quick Amount Presets", {x + 24.0f, y + 202.0f, cardW - 48.0f, 18.0f},
                    11.5f, theme::TextMuted(), true);
}

void ATMWindow::drawTransferPage(Gdiplus::Graphics& g, float x, float y, float w, float /*h*/) {
    if (!activeAccount_) {
        return;
    }
    const float cardW = std::min(680.0f, w);
    theme::drawCard(g, {x, y, cardW, 472.0f}, 14.0f);

    theme::drawCard(g, {x + 24.0f, y + 20.0f, cardW - 48.0f, 66.0f}, 10.0f,
                    theme::BgCardAlt(), theme::BorderSubtle());
    theme::drawText(g, theme::toWide("From Account #" + activeAccount_->getAccountNumber() +
                                     " (" + activeAccount_->getAccountType() + ")"),
                    {x + 40.0f, y + 28.0f, cardW - 80.0f, 18.0f}, 12.0f, theme::TextSecondary());
    theme::drawText(g, theme::toWide("Balance: " + bank::utils::formatCurrency(activeAccount_->getBalance())),
                    {x + 40.0f, y + 48.0f, cardW - 80.0f, 28.0f}, 19.0f, theme::AccentEmerald(), true);

    theme::drawText(g, L"Quick Select Destination Account", {x + 24.0f, y + 390.0f, cardW - 48.0f, 20.0f},
                    11.5f, theme::TextMuted(), true);
}

void ATMWindow::drawMiniStatementPage(Gdiplus::Graphics& g, float x, float y, float w, float h) {
    if (!activeAccount_) {
        return;
    }
    theme::drawCard(g, {x, y, w, h}, 14.0f);
    const auto records = atm_.getMiniStatement(activeAccount_->getAccountNumber(), 10);
    theme::drawText(g, theme::toWide("Last " + std::to_string(records.size()) +
                                     " Transactions for #" + activeAccount_->getAccountNumber()),
                    {x + 22.0f, y + 18.0f, w - 180.0f, 28.0f}, 15.5f, theme::TextPrimary(), true);

    drawMiniStatementTable(g, {x + 18.0f, y + 60.0f, w - 36.0f, h - 76.0f}, records, 10);
}

void ATMWindow::drawMiniStatementTable(Gdiplus::Graphics& g, const Gdiplus::RectF& area,
                                       const std::vector<bank::TransactionRecord>& records,
                                       std::size_t maxRows) {
    const float headerH = 30.0f;
    theme::fillRoundedRect(g, {area.X, area.Y, area.Width, headerH}, 6.0f, theme::BgCardAlt());

    const float colTsW = 148.0f;
    const float colTypeW = 122.0f;
    const float colAmtW = 126.0f;
    const float colBalW = 132.0f;
    const float colDetX = area.X + colTsW + colTypeW + colAmtW + colBalW;
    const float colDetW = std::max(60.0f, area.X + area.Width - colDetX - 8.0f);

    theme::drawText(g, L"TIMESTAMP", {area.X + 10.0f, area.Y, colTsW - 10.0f, headerH},
                    10.5f, theme::TextMuted(), true);
    theme::drawText(g, L"TYPE", {area.X + colTsW, area.Y, colTypeW, headerH},
                    10.5f, theme::TextMuted(), true);
    theme::drawText(g, L"AMOUNT", {area.X + colTsW + colTypeW, area.Y, colAmtW - 10.0f, headerH},
                    10.5f, theme::TextMuted(), true, Gdiplus::StringAlignmentFar);
    theme::drawText(g, L"BALANCE", {area.X + colTsW + colTypeW + colAmtW, area.Y, colBalW - 10.0f, headerH},
                    10.5f, theme::TextMuted(), true, Gdiplus::StringAlignmentFar);
    if (colDetW > 85.0f) {
        theme::drawText(g, L"DETAILS", {colDetX + 8.0f, area.Y, colDetW, headerH},
                        10.5f, theme::TextMuted(), true);
    }

    if (records.empty()) {
        theme::drawText(g, L"No transactions recorded yet.",
                        {area.X + 12.0f, area.Y + headerH + 20.0f, area.Width - 24.0f, 28.0f},
                        13.0f, theme::TextMuted());
        return;
    }

    const float rowH = std::min(38.0f, std::max(28.0f, (area.Height - headerH - 8.0f) / static_cast<float>(maxRows)));
    float ry = area.Y + headerH + 6.0f;

    // Show newest first for better ATM readability
    std::size_t rowIdx = 0;
    for (auto it = records.rbegin(); it != records.rend() && rowIdx < maxRows; ++it, ++rowIdx) {
        if (ry + rowH > area.Y + area.Height + 2.0f) {
            break;
        }
        if (rowIdx % 2 == 1) {
            theme::fillRoundedRect(g, {area.X, ry, area.Width, rowH}, 5.0f, theme::BgTableRowAlt());
        }

        const auto& rec = *it;
        const Gdiplus::Color typeCol = transactionTypeColor(rec.type);

        theme::drawText(g, theme::toWide(rec.timestamp), {area.X + 10.0f, ry, colTsW - 12.0f, rowH},
                        11.5f, theme::TextSecondary(), false, Gdiplus::StringAlignmentNear,
                        Gdiplus::StringAlignmentCenter, L"Consolas");

        theme::fillRoundedRect(g, {area.X + colTsW, ry + (rowH - 22.0f) / 2.0f, colTypeW - 12.0f, 22.0f}, 6.0f,
                               Gdiplus::Color(35, typeCol.GetR(), typeCol.GetG(), typeCol.GetB()));
        theme::drawText(g, theme::toWide(rec.type),
                        {area.X + colTsW, ry + (rowH - 22.0f) / 2.0f, colTypeW - 12.0f, 22.0f},
                        10.5f, typeCol, true, Gdiplus::StringAlignmentCenter);

        theme::drawText(g, theme::toWide(bank::utils::formatCurrency(rec.amount)),
                        {area.X + colTsW + colTypeW, ry, colAmtW - 10.0f, rowH},
                        12.0f, theme::TextPrimary(), true, Gdiplus::StringAlignmentFar);

        theme::drawText(g, theme::toWide(bank::utils::formatCurrency(rec.balanceAfter)),
                        {area.X + colTsW + colTypeW + colAmtW, ry, colBalW - 10.0f, rowH},
                        12.0f, rec.balanceAfter < 0.0 ? theme::AccentDanger() : theme::TextSecondary(),
                        false, Gdiplus::StringAlignmentFar);

        if (colDetW > 85.0f) {
            theme::drawText(g, theme::toWide(rec.details), {colDetX + 8.0f, ry, colDetW, rowH},
                            11.5f, theme::TextSecondary());
        }
        ry += rowH;
    }
}

void ATMWindow::drawSavingsInterestPage(Gdiplus::Graphics& g, float x, float y, float w, float /*h*/) {
    auto* sav = dynamic_cast<bank::SavingsAccount*>(activeAccount_);
    if (!sav) {
        theme::drawCard(g, {x, y, std::min(640.0f, w), 170.0f}, 14.0f);
        theme::drawText(g, L"Checking Account Selected", {x + 24.0f, y + 24.0f, 400.0f, 26.0f},
                        17.0f, theme::AccentAmber(), true);
        theme::drawText(g,
                        L"Interest calculation and crediting are exclusive to SavingsAccount objects.\n"
                        L"Checking accounts instead provide a 1,000.00 EGP overdraft credit facility.",
                        {x + 24.0f, y + 62.0f, std::min(580.0f, w - 48.0f), 72.0f},
                        13.0f, theme::TextSecondary(), false,
                        Gdiplus::StringAlignmentNear, Gdiplus::StringAlignmentNear);
        return;
    }

    // Summary Strip
    theme::drawCard(g, {x, y, w, 92.0f}, 14.0f, theme::BgCardAlt(), theme::BorderSubtle());
    theme::drawText(g, L"CURRENT SAVINGS BALANCE", {x + 24.0f, y + 18.0f, 260.0f, 18.0f},
                    11.0f, theme::TextSecondary(), true);
    theme::drawText(g, theme::toWide(bank::utils::formatCurrency(sav->getBalance())),
                    {x + 24.0f, y + 38.0f, 320.0f, 36.0f}, 26.0f, theme::AccentEmerald(), true);

    std::ostringstream rateStr;
    rateStr << std::fixed << std::setprecision(2) << (sav->getAnnualInterestRate() * 100.0) << "% APR";
    theme::drawText(g, L"ANNUAL INTEREST RATE", {x + w - 240.0f, y + 18.0f, 216.0f, 18.0f},
                    11.0f, theme::TextSecondary(), true, Gdiplus::StringAlignmentFar);
    theme::drawText(g, theme::toWide(rateStr.str()), {x + w - 240.0f, y + 38.0f, 216.0f, 36.0f},
                    24.0f, theme::AccentCyan(), true, Gdiplus::StringAlignmentFar);

    const float gap = 20.0f;
    const float halfW = (w - gap) / 2.0f;
    const float cardY = y + 114.0f;
    const float cardH = 212.0f;

    // Monthly Card
    theme::drawCard(g, {x, cardY, halfW, cardH}, 14.0f);
    theme::drawText(g, L"Projected Monthly Interest", {x + 24.0f, cardY + 22.0f, halfW - 48.0f, 24.0f},
                    15.0f, theme::TextPrimary(), true);
    theme::drawText(g, L"1 / 12 of annual yield on current balance",
                    {x + 24.0f, cardY + 46.0f, halfW - 48.0f, 18.0f}, 12.0f, theme::TextSecondary());
    theme::drawText(g, theme::toWide("+ " + bank::utils::formatCurrency(sav->calculateProjectedInterest(1.0 / 12.0))),
                    {x + 24.0f, cardY + 78.0f, halfW - 48.0f, 40.0f}, 26.0f, theme::AccentCyan(), true);

    // Annual Card
    const float rx = x + halfW + gap;
    theme::drawCard(g, {rx, cardY, halfW, cardH}, 14.0f);
    theme::drawText(g, L"Projected Annual Interest", {rx + 24.0f, cardY + 22.0f, halfW - 48.0f, 24.0f},
                    15.0f, theme::TextPrimary(), true);
    theme::drawText(g, L"Full 1-year yield credited immediately",
                    {rx + 24.0f, cardY + 46.0f, halfW - 48.0f, 18.0f}, 12.0f, theme::TextSecondary());
    theme::drawText(g, theme::toWide("+ " + bank::utils::formatCurrency(sav->calculateProjectedInterest(1.0))),
                    {rx + 24.0f, cardY + 78.0f, halfW - 48.0f, 40.0f}, 26.0f, theme::AccentEmerald(), true);
}

void ATMWindow::drawAuditLogPage(Gdiplus::Graphics& g, float x, float y, float w, float h) {
    theme::drawCard(g, {x, y, w, h}, 14.0f);

    const float listX = x + 18.0f;
    const float listY = y + 66.0f;
    const float listW = w - 36.0f;
    const float listH = h - 84.0f;
    theme::drawCard(g, {listX, listY, listW, listH}, 10.0f, theme::BgInput(), theme::BorderSubtle());

    if (auditLines_.empty()) {
        theme::drawText(g, L"No matching audit log entries found.",
                        {listX + 16.0f, listY + 18.0f, listW - 32.0f, 26.0f}, 13.0f, theme::TextMuted());
        return;
    }

    const float rowH = 26.0f;
    const int visibleRows = std::max(1, static_cast<int>((listH - 16.0f) / rowH));
    float ry = listY + 8.0f;

    for (int i = 0; i < visibleRows; ++i) {
        const std::size_t idx = static_cast<std::size_t>(auditScrollOffset_ + i);
        if (idx >= auditLines_.size()) {
            break;
        }
        const std::string& line = auditLines_[idx];
        const bool isFailed = (line.find("[FAILED]") != std::string::npos);
        const bool isSuccess = (line.find("[SUCCESS]") != std::string::npos);

        if (i % 2 == 1) {
            theme::fillRoundedRect(g, {listX + 6.0f, ry, listW - 12.0f, rowH}, 4.0f, theme::BgTableRowAlt());
        }

        const Gdiplus::Color lineColor = isFailed
            ? theme::AccentDanger()
            : (isSuccess ? theme::AccentEmerald() : theme::TextSecondary());
        theme::drawText(g, theme::toWide(line), {listX + 14.0f, ry, listW - 28.0f, rowH},
                        11.5f, lineColor, false, Gdiplus::StringAlignmentNear,
                        Gdiplus::StringAlignmentCenter, L"Consolas");
        ry += rowH;
    }
}

void ATMWindow::drawInputBoxes(Gdiplus::Graphics& g) {
    const HWND focused = GetFocus();
    InputFieldBox* all[] = {&input1_, &input2_, &input3_, &input4_, &pinInput_};

    for (const auto* box : all) {
        if (!box->visible) {
            continue;
        }
        const bool isFocused = (box->hwnd != nullptr && box->hwnd == focused);
        theme::drawText(g, box->label,
                        {box->boxRect.X, box->boxRect.Y - 22.0f, box->boxRect.Width, 18.0f},
                        12.0f, isFocused ? theme::AccentCyan() : theme::TextSecondary(), true);

        theme::fillRoundedRect(g, box->boxRect, 8.0f, theme::BgInput());
        theme::drawRoundedRect(g, box->boxRect, 8.0f,
                               isFocused ? theme::BorderActive() : theme::BorderSubtle(),
                               isFocused ? 1.8f : 1.0f);
    }
}

void ATMWindow::drawButtons(Gdiplus::Graphics& g) {
    for (const auto& btn : buttons_) {
        const bool hovered = (btn.id == hoveredButtonId_);
        const bool pressed = (btn.id == pressedButtonId_);

        Gdiplus::Color fill = theme::BgCardAlt();
        Gdiplus::Color border = theme::BorderSubtle();
        Gdiplus::Color textColor = theme::TextPrimary();
        float radius = 9.0f;
        float fontSize = 13.5f;
        bool bold = true;
        Gdiplus::StringAlignment align = Gdiplus::StringAlignmentCenter;

        switch (btn.style) {
            case ButtonStyle::Primary:
                fill = pressed ? theme::AccentEmeraldHover()
                               : (hovered ? theme::AccentEmeraldHover() : theme::AccentEmerald());
                border = fill;
                textColor = theme::BgCanvas();
                break;
            case ButtonStyle::Cyan:
                fill = pressed ? theme::AccentCyanHover()
                               : (hovered ? theme::AccentCyanHover() : theme::AccentCyan());
                border = fill;
                textColor = theme::BgCanvas();
                break;
            case ButtonStyle::Danger:
                fill = pressed ? theme::AccentDangerHover()
                               : (hovered ? theme::AccentDangerHover() : Gdiplus::Color(40, 239, 68, 68));
                border = theme::AccentDanger();
                textColor = hovered ? theme::TextPrimary() : theme::AccentDanger();
                break;
            case ButtonStyle::Secondary:
                fill = pressed ? theme::BgInput() : (hovered ? theme::BgCardAlt() : theme::BgCard());
                border = hovered ? theme::AccentCyan() : theme::BorderSubtle();
                textColor = theme::TextPrimary();
                break;
            case ButtonStyle::Nav:
                fill = btn.active ? Gdiplus::Color(40, 16, 185, 129)
                                  : (hovered ? theme::BgCard() : Gdiplus::Color(0, 0, 0, 0));
                border = btn.active ? theme::AccentEmerald() : Gdiplus::Color(0, 0, 0, 0);
                textColor = btn.active ? theme::AccentEmerald()
                                       : (hovered ? theme::TextPrimary() : theme::TextSecondary());
                align = Gdiplus::StringAlignmentNear;
                fontSize = 13.5f;
                break;
            case ButtonStyle::Keypad:
                fill = pressed ? theme::AccentEmerald()
                               : (hovered ? theme::BgCardAlt() : theme::BgInput());
                border = hovered ? theme::AccentCyan() : theme::BorderSubtle();
                textColor = pressed ? theme::BgCanvas() : theme::TextPrimary();
                fontSize = 20.0f;
                radius = 12.0f;
                break;
            case ButtonStyle::Chip:
                fill = pressed ? theme::BgInput() : (hovered ? theme::BgCardAlt() : theme::BgInput());
                border = hovered ? theme::AccentCyan() : theme::BorderSubtle();
                textColor = hovered ? theme::AccentCyan() : theme::TextSecondary();
                fontSize = 12.0f;
                bold = false;
                radius = 8.0f;
                break;
        }

        theme::fillRoundedRect(g, btn.rect, radius, fill);
        if (border.GetA() > 0) {
            theme::drawRoundedRect(g, btn.rect, radius, border, btn.active ? 1.4f : 1.0f);
        }

        Gdiplus::RectF textRect = btn.rect;
        if (align == Gdiplus::StringAlignmentNear) {
            textRect.X += 14.0f;
            textRect.Width -= 20.0f;
        }
        theme::drawText(g, btn.label, textRect, fontSize, textColor, bold, align);
    }
}

} // namespace bank::gui
