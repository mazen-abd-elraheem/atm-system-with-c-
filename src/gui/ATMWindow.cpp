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
constexpr int kMinWindowWidth = 900;
constexpr int kMinWindowHeight = 620;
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
    return theme::AccentRoyal();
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

    HDC screenDc = GetDC(nullptr);
    const int dpiX = screenDc ? GetDeviceCaps(screenDc, LOGPIXELSX) : 96;
    if (screenDc) {
        ReleaseDC(nullptr, screenDc);
    }
    dpiScale_ = std::max(1.0f, static_cast<float>(dpiX) / 96.0f);

    const int screenW = GetSystemMetrics(SM_CXSCREEN);
    const int screenH = GetSystemMetrics(SM_CYSCREEN);
    const int desiredClientW = std::min(static_cast<int>(1160.0f * dpiScale_), screenW - 60);
    const int desiredClientH = std::min(static_cast<int>(730.0f * dpiScale_), screenH - 80);

    RECT desiredRect{0, 0, desiredClientW, desiredClientH};
    const DWORD style = WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN;
    AdjustWindowRectEx(&desiredRect, style, FALSE, 0);

    const int winW = desiredRect.right - desiredRect.left;
    const int winH = desiredRect.bottom - desiredRect.top;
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
    const BOOL darkMode = FALSE;
    DwmSetWindowAttribute(hwnd_, DWMWA_USE_IMMERSIVE_DARK_MODE, &darkMode, sizeof(darkMode));
}

void ATMWindow::createFontsAndBrushes() {
    const int inputPx = -static_cast<int>(15.0f * dpiScale_);
    const int pinPx = -static_cast<int>(17.0f * dpiScale_);
    inputFont_ = CreateFontW(
        inputPx, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");

    pinFont_ = CreateFontW(
        pinPx, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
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
            mmi->ptMinTrackSize.x = static_cast<LONG>(kMinWindowWidth * dpiScale_);
            mmi->ptMinTrackSize.y = static_cast<LONG>(kMinWindowHeight * dpiScale_);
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
        case WM_KEYDOWN: {
            if (wParam == VK_RETURN) {
                submitCurrentPage();
                return 0;
            }
            return 0;
        }
        case WM_MOUSEWHEEL: {
            if (currentPage_ == Page::AuditLog) {
                const int delta = GET_WHEEL_DELTA_WPARAM(wParam);
                auditScrollOffset_ -= (delta > 0 ? 3 : -3);
                const int maxScroll = std::max(0, static_cast<int>(auditLines_.size()) - getAuditVisibleRows());
                auditScrollOffset_ = std::clamp(auditScrollOffset_, 0, maxScroll);
                InvalidateRect(hwnd_, nullptr, FALSE);
            } else if (currentPage_ == Page::AdminUsers) {
                const int delta = GET_WHEEL_DELTA_WPARAM(wParam);
                usersScrollOffset_ -= (delta > 0 ? 1 : -1);
                const int maxScroll = std::max(0, static_cast<int>(atm_.getAccounts().size()) - 7);
                usersScrollOffset_ = std::clamp(usersScrollOffset_, 0, maxScroll);
                rebuildInteractiveLayout();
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
    const bool hadToast = (toastLevel_ != ToastLevel::None && !toastMessage_.empty());
    toastLevel_ = level;
    toastMessage_ = message;
    const bool hasToast = (toastLevel_ != ToastLevel::None && !toastMessage_.empty());
    if (hadToast != hasToast && hwnd_) {
        rebuildInteractiveLayout();
    }
    if (hwnd_) {
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

ATMWindow::LayoutMetrics ATMWindow::getLayoutMetrics() const {
    LayoutMetrics m;
    const float lw = logicalWidth();
    const float lh = logicalHeight();
    m.sideW = (lw < 1040.0f) ? 216.0f : 244.0f;
    m.contentX = m.sideW + 24.0f;
    m.contentW = std::max(420.0f, lw - m.sideW - 48.0f);
    m.hasToast = (toastLevel_ != ToastLevel::None && !toastMessage_.empty());
    m.contentY = m.hasToast ? 124.0f : 80.0f;
    m.contentH = std::max(380.0f, lh - m.contentY - 24.0f);
    return m;
}

int ATMWindow::getAuditVisibleRows() const {
    const LayoutMetrics m = getLayoutMetrics();
    const float listH = m.contentH - 84.0f;
    return std::max(1, static_cast<int>((listH - 16.0f) / 26.0f));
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
    if (page == Page::AdminUsers) {
        if (adminSelectedAccount_.empty() && !atm_.getAccounts().empty()) {
            adminSelectedAccount_ = atm_.getAccounts().front()->getAccountNumber();
        }
        if (!adminSelectedAccount_.empty()) {
            selectAdminEditAccount(adminSelectedAccount_);
        }
    }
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

    const int padX = static_cast<int>(12.0f * dpiScale_);
    const int editH = static_cast<int>(22.0f * dpiScale_);
    const int editX = static_cast<int>(boxRect.X * dpiScale_) + padX;
    const int editY = static_cast<int>((boxRect.Y + boxRect.Height * 0.5f) * dpiScale_ - editH * 0.5f);
    const int editW = std::max(40, static_cast<int>(boxRect.Width * dpiScale_) - padX * 2);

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
    const float fx = static_cast<float>(x) / dpiScale_;
    const float fy = static_cast<float>(y) / dpiScale_;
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
    const int maxScroll = std::max(0, static_cast<int>(auditLines_.size()) - getAuditVisibleRows());
    auditScrollOffset_ = std::clamp(auditScrollOffset_, 0, maxScroll);
}

void ATMWindow::rebuildInteractiveLayout() {
    buttons_.clear();
    nextButtonId_ = 1;
    hideAllInputs();

    const LayoutMetrics m = getLayoutMetrics();
    const float sideW = m.sideW;
    const float contentX = m.contentX;
    const float contentW = m.contentW;
    const float contentY = m.contentY;
    const float contentH = m.contentH;

    // 1. Sidebar Navigation Buttons
    float navY = (activeAccount_ || adminAuthenticated_) ? 156.0f : 48.0f;
    const float navX = 18.0f;
    const float navW = sideW - 36.0f;
    const float navH = 42.0f;
    const float navGap = 8.0f;

    if (!activeAccount_ && !adminAuthenticated_) {
        addButton({navX, navY, navW, navH}, L"ATM Sign In", ButtonStyle::Nav,
                  [this] { setPage(Page::Login); }, currentPage_ == Page::Login);
        navY += navH + navGap;
        addButton({navX, navY, navW, navH}, L"Admin Sign In", ButtonStyle::Nav,
                  [this] { setPage(Page::AdminLogin); }, currentPage_ == Page::AdminLogin);
    } else if (adminAuthenticated_) {
        addButton({navX, navY, navW, navH}, L"Users & Edit", ButtonStyle::Nav,
                  [this] { setPage(Page::AdminUsers); }, currentPage_ == Page::AdminUsers);
        navY += navH + navGap;
        addButton({navX, navY, navW, navH}, L"Create Account", ButtonStyle::Nav,
                  [this] { setPage(Page::CreateAccount); }, currentPage_ == Page::CreateAccount);
        navY += navH + navGap;
        addButton({navX, navY, navW, navH}, L"Compare Accounts", ButtonStyle::Nav,
                  [this] { setPage(Page::CompareAccounts); }, currentPage_ == Page::CompareAccounts);
        navY += navH + navGap;
        addButton({navX, navY, navW, navH}, L"Unlock Account", ButtonStyle::Nav,
                  [this] { setPage(Page::AdminUnlock); }, currentPage_ == Page::AdminUnlock);
        navY += navH + navGap;
        addButton({navX, navY, navW, navH}, L"Audit Log", ButtonStyle::Nav,
                  [this] {
                      auditFilter_ = AuditFilter::All;
                      auditScrollOffset_ = 0;
                      setPage(Page::AuditLog);
                  },
                  currentPage_ == Page::AuditLog);

        const float logoutY = logicalHeight() - 66.0f;
        addButton({navX, logoutY, navW, 44.0f}, L"Sign Out Admin", ButtonStyle::Danger,
                  [this] { handleAdminLogout(); });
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

        const float logoutY = logicalHeight() - 66.0f;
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
            placeInput(input1_, {contentX + 24.0f, contentY + 90.0f, leftW - 48.0f, 42.0f},
                       L"Account Number", L"e.g. 1001 or 2001");
            placeInput(pinInput_, {contentX + 24.0f, contentY + 166.0f, leftW - 48.0f, 42.0f},
                       L"4-Digit Security PIN", L"Enter 4-digit PIN");

            addButton({contentX + 24.0f, contentY + 226.0f, leftW - 48.0f, 44.0f},
                      L"Sign In to ATM", ButtonStyle::Primary,
                      [this] { handleLoginSubmit(); });

            // Clickable demo account chips inside the bottom card on left
            float chipY = contentY + 332.0f;
            const auto& accounts = atm_.getAccounts();
            const std::size_t maxDemo = std::min<std::size_t>(accounts.size(), 5);
            for (std::size_t i = 0; i < maxDemo; ++i) {
                const auto& acc = *accounts[i];
                const std::string accNum = acc.getAccountNumber();
                const std::string label = "#" + accNum + "  " + acc.getAccountType() +
                                          "  (" + acc.getAccountHolderName() + ")  |  PIN: " + acc.getPin() +
                                          (acc.isLocked() ? "  [LOCKED]" : "");
                addButton({contentX + 24.0f, chipY, leftW - 48.0f, 30.0f},
                          theme::toWide(label), ButtonStyle::Chip,
                          [this, accNum] {
                              setEditText(input1_.hwnd, accNum);
                              clearPinDigits();
                              SetFocus(pinInput_.hwnd);
                              setToast(ToastLevel::Info,
                                       "Account #" + accNum + " selected. Enter PIN via keyboard or keypad.");
                          });
                chipY += 35.0f;
            }

            // Right Card: Interactive Numeric PIN Keypad
            const float padInnerX = rightX + 24.0f;
            const float padInnerW = rightW - 48.0f;
            const float keyGap = 10.0f;
            const float keyW = (padInnerW - keyGap * 2.0f) / 3.0f;
            const float keyH = std::clamp((contentH - 186.0f) / 4.2f, 46.0f, 60.0f);
            const float padStartY = contentY + 148.0f;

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

        case Page::AdminLogin: {
            const float gap = 22.0f;
            const float leftW = std::min(430.0f, contentW * 0.52f);
            const float rightX = contentX + leftW + gap;
            const float rightW = contentW - leftW - gap;

            placeInput(pinInput_, {contentX + 24.0f, contentY + 112.0f, leftW - 48.0f, 44.0f},
                       L"Administrator Master PIN (Default: 9999)", L"Enter 4-digit Admin PIN");

            addButton({contentX + 24.0f, contentY + 178.0f, leftW - 48.0f, 46.0f},
                      L"Sign In as Administrator", ButtonStyle::Primary,
                      [this] { handleAdminLoginSubmit(); });

            // Right Card: Interactive PIN Keypad
            const float padInnerX = rightX + 24.0f;
            const float padInnerW = rightW - 48.0f;
            const float keyGap = 10.0f;
            const float keyW = (padInnerW - keyGap * 2.0f) / 3.0f;
            const float keyH = std::clamp((contentH - 186.0f) / 4.2f, 46.0f, 60.0f);
            const float padStartY = contentY + 148.0f;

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

        case Page::AdminUsers: {
            const float gap = 20.0f;
            const float leftW = std::max(340.0f, contentW * 0.56f);
            const float rightX = contentX + leftW + gap;
            const float rightW = contentW - leftW - gap;

            // Scroll buttons if > 7 accounts
            const auto& accounts = atm_.getAccounts();
            if (accounts.size() > 7) {
                addButton({contentX + leftW - 132.0f, contentY + 14.0f, 52.0f, 28.0f}, L"Up",
                          ButtonStyle::Secondary, [this] {
                              usersScrollOffset_ = std::max(0, usersScrollOffset_ - 1);
                              rebuildInteractiveLayout();
                              InvalidateRect(hwnd_, nullptr, FALSE);
                          });
                addButton({contentX + leftW - 72.0f, contentY + 14.0f, 52.0f, 28.0f}, L"Down",
                          ButtonStyle::Secondary, [this, &accounts] {
                              const int maxScroll = std::max(0, static_cast<int>(accounts.size()) - 7);
                              usersScrollOffset_ = std::min(maxScroll, usersScrollOffset_ + 1);
                              rebuildInteractiveLayout();
                              InvalidateRect(hwnd_, nullptr, FALSE);
                          });
            }

            float rowY = contentY + 60.0f;
            const int visibleCount = 7;
            for (int i = 0; i < visibleCount; ++i) {
                const std::size_t idx = static_cast<std::size_t>(usersScrollOffset_ + i);
                if (idx >= accounts.size()) {
                    break;
                }
                const auto& acc = *accounts[idx];
                const std::string accNum = acc.getAccountNumber();
                const bool selected = (accNum == adminSelectedAccount_);
                const std::string rowLabel = "#" + accNum + "  " + acc.getAccountType() +
                                             "  |  " + acc.getAccountHolderName() +
                                             "  |  " + bank::utils::formatCurrency(acc.getBalance()) +
                                             (acc.isLocked() ? "  [LOCKED]" : "");
                addButton({contentX + 18.0f, rowY, leftW - 36.0f, 44.0f},
                          theme::toWide(rowLabel),
                          selected ? ButtonStyle::Royal : ButtonStyle::Chip,
                          [this, accNum] {
                              selectAdminEditAccount(accNum);
                              rebuildInteractiveLayout();
                              InvalidateRect(hwnd_, nullptr, FALSE);
                          },
                          selected);
                rowY += 52.0f;
            }

            // Right Card: Edit Selected Account
            const float editX = rightX + 20.0f;
            const float editW = rightW - 40.0f;
            placeInput(input1_, {editX, contentY + 114.0f, editW, 42.0f},
                       L"Account Holder Name", L"Full name");
            placeInput(input2_, {editX, contentY + 190.0f, editW, 42.0f},
                       L"4-Digit PIN", L"4 digits");
            placeInput(input3_, {editX, contentY + 266.0f, editW, 42.0f},
                       L"Balance (EGP)", L"e.g. 5000.00");

            addButton({editX, contentY + 328.0f, editW, 44.0f},
                      L"Save Account Changes", ButtonStyle::Primary,
                      [this] { handleAdminSaveEditSubmit(); });

            const bank::Account* selAcc = atm_.findAccount(adminSelectedAccount_);
            const bool isLocked = selAcc ? selAcc->isLocked() : false;
            addButton({editX, contentY + 382.0f, editW, 42.0f},
                      isLocked ? L"Unlock Account" : L"Lock Account",
                      isLocked ? ButtonStyle::Royal : ButtonStyle::Danger,
                      [this] { handleAdminToggleLock(); },
                      false, selAcc != nullptr);
            break;
        }

        case Page::CreateAccount: {
            const float cardW = std::min(680.0f, contentW);
            const float fieldW = (cardW - 72.0f) / 2.0f;
            const float col1X = contentX + 24.0f;
            const float col2X = col1X + fieldW + 24.0f;

            addButton({col1X, contentY + 86.0f, fieldW, 44.0f},
                      L"Savings Account",
                      createSavingsSelected_ ? ButtonStyle::Royal : ButtonStyle::Secondary,
                      [this] {
                          createSavingsSelected_ = true;
                          rebuildInteractiveLayout();
                          InvalidateRect(hwnd_, nullptr, FALSE);
                      },
                      createSavingsSelected_);

            addButton({col2X, contentY + 86.0f, fieldW, 44.0f},
                      L"Checking Account",
                      !createSavingsSelected_ ? ButtonStyle::Royal : ButtonStyle::Secondary,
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
            const float fieldW = (contentW - 72.0f) / 2.0f;
            const float col1X = contentX + 24.0f;
            const float col2X = col1X + fieldW + 24.0f;

            placeInput(input1_, {col1X, contentY + 92.0f, fieldW, 44.0f},
                       L"First Account Number", L"e.g. 1001");
            placeInput(input2_, {col2X, contentY + 92.0f, fieldW, 44.0f},
                       L"Second Account Number", L"e.g. 2001");

            addButton({col1X, contentY + 158.0f, std::min(240.0f, fieldW), 44.0f},
                      L"Compare Accounts", ButtonStyle::Primary,
                      [this] { handleCompareSubmit(); });
            break;
        }

        case Page::AdminUnlock: {
            const float cardW = std::min(620.0f, contentW);
            const float innerX = contentX + 24.0f;
            const float innerW = cardW - 48.0f;

            placeInput(input1_, {innerX, contentY + 96.0f, innerW, 44.0f},
                       L"Locked Account Number", L"e.g. 1001");

            addButton({innerX, contentY + 164.0f, innerW, 46.0f},
                      L"Unlock Account", ButtonStyle::Primary,
                      [this] { handleAdminUnlockSubmit(); });

            // Locked accounts quick-select chips
            float chipX = innerX;
            float chipY = contentY + 292.0f;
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
                              SetFocus(input1_.hwnd);
                          });
                chipX += chipW + 10.0f;
            }
            break;
        }

        case Page::Overview: {
            const float qaY = contentY + 184.0f;
            const float qaGap = 12.0f;
            if (contentW >= 640.0f) {
                const float qaW = (contentW - qaGap * 3.0f) / 4.0f;
                addButton({contentX, qaY, qaW, 42.0f}, L"Deposit", ButtonStyle::Primary,
                          [this] { setPage(Page::Deposit); });
                addButton({contentX + (qaW + qaGap), qaY, qaW, 42.0f}, L"Withdraw", ButtonStyle::Royal,
                          [this] { setPage(Page::Withdraw); });
                addButton({contentX + 2.0f * (qaW + qaGap), qaY, qaW, 42.0f}, L"Transfer", ButtonStyle::Secondary,
                          [this] { setPage(Page::Transfer); });
                addButton({contentX + 3.0f * (qaW + qaGap), qaY, qaW, 42.0f}, L"Full Statement", ButtonStyle::Secondary,
                          [this] { setPage(Page::MiniStatement); });
            } else {
                const float qaW = (contentW - qaGap) / 2.0f;
                addButton({contentX, qaY, qaW, 40.0f}, L"Deposit", ButtonStyle::Primary,
                          [this] { setPage(Page::Deposit); });
                addButton({contentX + qaW + qaGap, qaY, qaW, 40.0f}, L"Withdraw", ButtonStyle::Royal,
                          [this] { setPage(Page::Withdraw); });
                addButton({contentX, qaY + 50.0f, qaW, 40.0f}, L"Transfer", ButtonStyle::Secondary,
                          [this] { setPage(Page::Transfer); });
                addButton({contentX + qaW + qaGap, qaY + 50.0f, qaW, 40.0f}, L"Full Statement", ButtonStyle::Secondary,
                          [this] { setPage(Page::MiniStatement); });
            }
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
                      L"Confirm Cash Withdrawal", ButtonStyle::Royal,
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
                          L"Apply Monthly Interest (1/12 yr)", ButtonStyle::Royal,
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
            addButton({fx, fy, 102.0f, 34.0f}, L"All Events",
                      auditFilter_ == AuditFilter::All ? ButtonStyle::Royal : ButtonStyle::Secondary,
                      [this] {
                          auditFilter_ = AuditFilter::All;
                          auditScrollOffset_ = 0;
                          refreshAuditLines();
                          rebuildInteractiveLayout();
                          InvalidateRect(hwnd_, nullptr, FALSE);
                      },
                      auditFilter_ == AuditFilter::All);
            fx += 110.0f;

            addButton({fx, fy, 108.0f, 34.0f}, L"Failed Only",
                      auditFilter_ == AuditFilter::FailedOnly ? ButtonStyle::Danger : ButtonStyle::Secondary,
                      [this] {
                          auditFilter_ = AuditFilter::FailedOnly;
                          auditScrollOffset_ = 0;
                          refreshAuditLines();
                          rebuildInteractiveLayout();
                          InvalidateRect(hwnd_, nullptr, FALSE);
                      },
                      auditFilter_ == AuditFilter::FailedOnly);
            fx += 116.0f;

            if (activeAccount_) {
                addButton({fx, fy, 136.0f, 34.0f}, L"Current Account",
                          auditFilter_ == AuditFilter::CurrentAccount ? ButtonStyle::Royal : ButtonStyle::Secondary,
                          [this] {
                              auditFilter_ = AuditFilter::CurrentAccount;
                              auditScrollOffset_ = 0;
                              refreshAuditLines();
                              rebuildInteractiveLayout();
                              InvalidateRect(hwnd_, nullptr, FALSE);
                          },
                          auditFilter_ == AuditFilter::CurrentAccount);
            }

            addButton({contentX + contentW - 246.0f, fy, 68.0f, 34.0f}, L"Up", ButtonStyle::Secondary,
                      [this] {
                          auditScrollOffset_ = std::max(0, auditScrollOffset_ - 5);
                          InvalidateRect(hwnd_, nullptr, FALSE);
                      });
            addButton({contentX + contentW - 170.0f, fy, 68.0f, 34.0f}, L"Down", ButtonStyle::Secondary,
                      [this] {
                          const int maxScroll = std::max(0, static_cast<int>(auditLines_.size()) - getAuditVisibleRows());
                          auditScrollOffset_ = std::min(maxScroll, auditScrollOffset_ + 5);
                          InvalidateRect(hwnd_, nullptr, FALSE);
                      });
            addButton({contentX + contentW - 94.0f, fy, 76.0f, 34.0f}, L"Refresh", ButtonStyle::Primary,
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
        case Page::AdminLogin:      handleAdminLoginSubmit(); break;
        case Page::AdminUsers:      handleAdminSaveEditSubmit(); break;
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

void ATMWindow::handleAdminLoginSubmit() {
    const std::string pin = getEditText(pinInput_.hwnd);
    if (pin.empty()) {
        setToast(ToastLevel::Error, "Please enter the Administrator PIN.");
        SetFocus(pinInput_.hwnd);
        return;
    }
    if (!atm_.verifyAdminPin(pin)) {
        clearPinDigits();
        setToast(ToastLevel::Error, "Invalid Administrator PIN.");
        SetFocus(pinInput_.hwnd);
        return;
    }
    adminAuthenticated_ = true;
    activeAccount_ = nullptr;
    adminSelectedAccount_.clear();
    usersScrollOffset_ = 0;
    setPage(Page::AdminUsers, false);
    setToast(ToastLevel::Success, "Signed in as Administrator.");
}

void ATMWindow::handleAdminLogout() {
    adminAuthenticated_ = false;
    adminSelectedAccount_.clear();
    auditFilter_ = AuditFilter::All;
    setPage(Page::Login, false);
    setToast(ToastLevel::Info, "Signed out of Administrator session.");
}

void ATMWindow::selectAdminEditAccount(const std::string& accNum) {
    adminSelectedAccount_ = accNum;
    const bank::Account* acc = atm_.findAccount(accNum);
    if (!acc) {
        return;
    }
    setEditText(input1_.hwnd, acc->getAccountHolderName());
    setEditText(input2_.hwnd, acc->getPin());
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2) << acc->getBalance();
    setEditText(input3_.hwnd, oss.str());
}

void ATMWindow::handleAdminSaveEditSubmit() {
    if (adminSelectedAccount_.empty()) {
        setToast(ToastLevel::Error, "Select an account from the list first.");
        return;
    }
    const bank::Account* existing = atm_.findAccount(adminSelectedAccount_);
    if (!existing) {
        setToast(ToastLevel::Error, "Selected account no longer exists.");
        return;
    }

    const std::string newHolder = getEditText(input1_.hwnd);
    const std::string newPin = getEditText(input2_.hwnd);
    const std::string balStr = getEditText(input3_.hwnd);

    double newBalance = 0.0;
    try {
        newBalance = bank::utils::parseDoubleStrict(balStr);
    } catch (const bank::BankException& ex) {
        setToast(ToastLevel::Error, ex.what());
        return;
    }

    try {
        atm_.adminUpdateAccount(adminSelectedAccount_, newHolder, newPin, newBalance, existing->isLocked());
        rebuildInteractiveLayout();
        selectAdminEditAccount(adminSelectedAccount_);
        setToast(ToastLevel::Success, "Updated account #" + adminSelectedAccount_ + " successfully.");
    } catch (const bank::BankException& ex) {
        setToast(ToastLevel::Error, ex.what());
    }
}

void ATMWindow::handleAdminToggleLock() {
    if (adminSelectedAccount_.empty()) {
        return;
    }
    const bank::Account* existing = atm_.findAccount(adminSelectedAccount_);
    if (!existing) {
        return;
    }
    const bool nextLocked = !existing->isLocked();
    try {
        atm_.adminUpdateAccount(adminSelectedAccount_,
                                existing->getAccountHolderName(),
                                existing->getPin(),
                                existing->getBalance(),
                                nextLocked);
        rebuildInteractiveLayout();
        selectAdminEditAccount(adminSelectedAccount_);
        setToast(nextLocked ? ToastLevel::Warning : ToastLevel::Success,
                 "Account #" + adminSelectedAccount_ + (nextLocked ? " locked." : " unlocked."));
    } catch (const bank::BankException& ex) {
        setToast(ToastLevel::Error, ex.what());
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

    try {
        atm_.unlockAccount(accNum, atm_.getAdminPin());
        clearInputs();
        rebuildInteractiveLayout();
        setToast(ToastLevel::Success, "Account #" + accNum + " has been unlocked and reset.");
    } catch (const bank::BankException& ex) {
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
        g.ScaleTransform(dpiScale_, dpiScale_);

        const float lw = logicalWidth();
        const float lh = logicalHeight();

        // Background canvas
        Gdiplus::SolidBrush bgBrush(theme::BgCanvas());
        g.FillRectangle(&bgBrush, 0.0f, 0.0f, lw, lh);

        const LayoutMetrics m = getLayoutMetrics();
        drawSidebar(g, m.sideW, lh);
        drawHeaderAndToast(g, m.contentX, m.contentW);
        drawPageContent(g, m.contentX, m.contentY, m.contentW, m.contentH);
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

    Gdiplus::Pen divPen(Gdiplus::Color(255, 22, 42, 74), 1.0f);
    g.DrawLine(&divPen, width - 1.0f, 0.0f, width - 1.0f, height);

    if (activeAccount_) {
        const Gdiplus::RectF profileRect(18.0f, 20.0f, width - 36.0f, 114.0f);
        theme::drawCard(g, profileRect, 12.0f, theme::BgSidebarCard(), Gdiplus::Color(255, 30, 58, 95));

        const bool isSavings = (activeAccount_->getAccountType() == "Savings");
        const Gdiplus::Color badgeColor = isSavings ? theme::AccentSky() : Gdiplus::Color(255, 52, 211, 153);
        theme::fillRoundedRect(g, {30.0f, 32.0f, 78.0f, 22.0f}, 6.0f,
                               Gdiplus::Color(35, badgeColor.GetR(), badgeColor.GetG(), badgeColor.GetB()));
        theme::drawText(g, theme::toWide(activeAccount_->getAccountType()),
                        {30.0f, 32.0f, 78.0f, 22.0f}, 11.0f, badgeColor, true,
                        Gdiplus::StringAlignmentCenter);

        theme::drawText(g, theme::toWide("#" + activeAccount_->getAccountNumber()),
                        {114.0f, 32.0f, width - 140.0f, 22.0f}, 12.0f, theme::TextOnDarkMuted(), true,
                        Gdiplus::StringAlignmentFar, Gdiplus::StringAlignmentCenter, L"Consolas");

        theme::drawText(g, theme::toWide(activeAccount_->getAccountHolderName()),
                        {30.0f, 62.0f, width - 60.0f, 24.0f}, 14.5f, theme::TextOnDark(), true);

        const Gdiplus::Color balColor = activeAccount_->getBalance() < 0.0
            ? Gdiplus::Color(255, 248, 113, 113)
            : theme::TextOnDark();
        theme::drawText(g, theme::toWide(bank::utils::formatCurrency(activeAccount_->getBalance())),
                        {30.0f, 90.0f, width - 60.0f, 28.0f}, 16.0f, balColor, true,
                        Gdiplus::StringAlignmentNear, Gdiplus::StringAlignmentCenter, L"Consolas");
    } else if (adminAuthenticated_) {
        const Gdiplus::RectF profileRect(18.0f, 20.0f, width - 36.0f, 114.0f);
        theme::drawCard(g, profileRect, 12.0f, theme::BgSidebarCard(), Gdiplus::Color(255, 30, 58, 95));

        theme::fillRoundedRect(g, {30.0f, 32.0f, 68.0f, 22.0f}, 6.0f,
                               Gdiplus::Color(40, 96, 165, 250));
        theme::drawText(g, L"ADMIN",
                        {30.0f, 32.0f, 68.0f, 22.0f}, 11.0f, theme::AccentSky(), true,
                        Gdiplus::StringAlignmentCenter);

        theme::drawText(g, L"Administrator",
                        {30.0f, 64.0f, width - 60.0f, 24.0f}, 15.0f, theme::TextOnDark(), true);
        theme::drawText(g, L"Full System Access",
                        {30.0f, 90.0f, width - 60.0f, 22.0f}, 12.0f, theme::TextOnDarkMuted(), false);
    } else {
        theme::drawText(g, L"MENU", {22.0f, 22.0f, width - 44.0f, 18.0f},
                        10.5f, theme::TextOnDarkMuted(), true);
    }
}

void ATMWindow::drawHeaderAndToast(Gdiplus::Graphics& g, float contentX, float contentW) {
    std::wstring title = L"ATM Terminal";
    std::wstring subtitle = L"PIN authentication and audit logging";

    switch (currentPage_) {
        case Page::Login:
            title = L"Sign in to Neo Bank ATM";
            subtitle = L"Enter your account number and 4-digit PIN. Accounts lock after 3 failed attempts.";
            break;
        case Page::AdminLogin:
            title = L"Administrator sign in";
            subtitle = L"Enter the Administrator PIN to manage users, accounts, unlocks, and audit logs.";
            break;
        case Page::AdminUsers:
            title = L"Users and account management";
            subtitle = L"View all accounts and select any user to edit their name, PIN, balance, or lock status.";
            break;
        case Page::CreateAccount:
            title = L"Open a new bank account";
            subtitle = L"Choose Savings (500 EGP minimum, 5% annual interest) or Checking (1,000 EGP overdraft).";
            break;
        case Page::CompareAccounts:
            title = L"Compare two accounts";
            subtitle = L"Check account identity and compare available balances side by side.";
            break;
        case Page::AdminUnlock:
            title = L"Administrator account unlock";
            subtitle = L"Reset failed PIN attempts and restore a locked account with the Admin PIN.";
            break;
        case Page::Overview:
            title = L"Account overview";
            subtitle = L"Current balance, account rules, and recent transactions.";
            break;
        case Page::Deposit:
            title = L"Deposit funds";
            subtitle = L"Credit cash directly to your active account balance.";
            break;
        case Page::Withdraw:
            title = L"Withdraw funds";
            subtitle = L"Withdraw cash within your Savings floor or Checking overdraft limit.";
            break;
        case Page::Transfer:
            title = L"Transfer funds";
            subtitle = L"Move money to another account with self-transfer protection.";
            break;
        case Page::MiniStatement:
            title = L"Mini-statement";
            subtitle = L"Last 10 recorded transactions for your account.";
            break;
        case Page::SavingsInterest:
            title = L"Savings interest";
            subtitle = L"Preview and apply monthly or annual compound interest.";
            break;
        case Page::AuditLog:
            title = L"Security audit log";
            subtitle = L"Timestamped record of every ATM operation.";
            break;
    }

    theme::drawText(g, title, {contentX, 16.0f, contentW, 28.0f}, 21.0f, theme::TextPrimary(), true);
    theme::drawText(g, subtitle, {contentX, 46.0f, contentW, 18.0f}, 12.5f, theme::TextSecondary(), false);

    // Toast / Status Banner
    if (toastLevel_ != ToastLevel::None && !toastMessage_.empty()) {
        Gdiplus::Color accent = theme::AccentRoyal();
        Gdiplus::Color fill(255, 239, 246, 255);
        std::wstring tag = L"INFO";

        if (toastLevel_ == ToastLevel::Success) {
            accent = theme::AccentEmerald();
            fill = Gdiplus::Color(255, 236, 253, 245);
            tag = L"OK";
        } else if (toastLevel_ == ToastLevel::Warning) {
            accent = theme::AccentAmber();
            fill = Gdiplus::Color(255, 255, 251, 235);
            tag = L"WARN";
        } else if (toastLevel_ == ToastLevel::Error) {
            accent = theme::AccentDanger();
            fill = Gdiplus::Color(255, 254, 242, 242);
            tag = L"ERROR";
        }

        const Gdiplus::RectF banner(contentX, 74.0f, contentW, 36.0f);
        theme::drawCard(g, banner, 8.0f, fill, accent);
        theme::fillRoundedRect(g, {contentX + 8.0f, 81.0f, 54.0f, 22.0f}, 6.0f, accent);
        theme::drawText(g, tag, {contentX + 8.0f, 81.0f, 54.0f, 22.0f}, 10.5f, theme::TextOnDark(), true,
                        Gdiplus::StringAlignmentCenter);
        theme::drawText(g, theme::toWide(toastMessage_),
                        {contentX + 72.0f, 74.0f, contentW - 84.0f, 36.0f},
                        12.5f, theme::TextPrimary(), false);
    }
}

void ATMWindow::drawPageContent(Gdiplus::Graphics& g, float x, float y, float w, float h) {
    switch (currentPage_) {
        case Page::Login:           drawLoginPage(g, x, y, w, h); break;
        case Page::AdminLogin:      drawAdminLoginPage(g, x, y, w, h); break;
        case Page::AdminUsers:      drawAdminUsersPage(g, x, y, w, h); break;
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
    const float gap = 20.0f;
    const float leftW = std::min(430.0f, w * 0.52f);
    const float rightX = x + leftW + gap;
    const float rightW = w - leftW - gap;

    // Left Top Card: Sign In Form
    theme::drawCard(g, {x, y, leftW, 286.0f}, 14.0f, theme::BgCard(), theme::BorderSubtle(), true);
    theme::drawText(g, L"Account Sign In", {x + 24.0f, y + 18.0f, leftW - 48.0f, 24.0f},
                    16.0f, theme::TextPrimary(), true);
    theme::drawText(g, L"Enter credentials or use the PIN pad.",
                    {x + 24.0f, y + 42.0f, leftW - 48.0f, 18.0f}, 12.0f, theme::TextSecondary());

    // Left Bottom Card: Demo Accounts Helper
    const float totalColH = std::max(516.0f, h);
    const float demoY = y + 300.0f;
    const float demoH = totalColH - 300.0f;
    theme::drawCard(g, {x, demoY, leftW, demoH}, 14.0f, theme::BgCard(), theme::BorderSubtle(), true);
    theme::drawText(g, L"Team Demo Accounts (Click to Fill)",
                    {x + 24.0f, demoY + 10.0f, leftW - 48.0f, 20.0f}, 12.5f, theme::AccentNavy(), true);

    // Right Card: Interactive PIN Keypad
    theme::drawCard(g, {rightX, y, rightW, totalColH}, 14.0f, theme::BgCard(), theme::BorderSubtle(), true);
    theme::drawText(g, L"PIN Keypad", {rightX + 24.0f, y + 18.0f, rightW - 48.0f, 24.0f},
                    16.0f, theme::TextPrimary(), true);
    theme::drawText(g, L"Click digits to enter your 4-digit PIN.",
                    {rightX + 24.0f, y + 44.0f, rightW - 48.0f, 18.0f}, 12.0f, theme::TextSecondary());

    // Visual 4-dot PIN indicator bar
    const std::string pinText = getEditText(pinInput_.hwnd);
    const float dotBarX = rightX + 24.0f;
    const float dotBarW = rightW - 48.0f;
    theme::drawCard(g, {dotBarX, y + 78.0f, dotBarW, 52.0f}, 10.0f, theme::BgCardAlt(), theme::BorderSubtle());

    const float dotSize = 13.0f;
    const float dotGap = 24.0f;
    const float totalDotsW = 4.0f * dotSize + 3.0f * dotGap;
    const float startDotX = dotBarX + (dotBarW - totalDotsW) / 2.0f;
    const float dotY = y + 78.0f + (52.0f - dotSize) / 2.0f;

    for (int i = 0; i < 4; ++i) {
        const bool filled = static_cast<std::size_t>(i) < pinText.size();
        const Gdiplus::RectF dotRect(startDotX + i * (dotSize + dotGap), dotY, dotSize, dotSize);
        if (filled) {
            Gdiplus::SolidBrush fillBrush(theme::AccentNavy());
            g.FillEllipse(&fillBrush, dotRect);
        } else {
            Gdiplus::Pen ringPen(theme::BorderInput(), 2.0f);
            g.DrawEllipse(&ringPen, dotRect);
        }
    }
}

void ATMWindow::drawAdminLoginPage(Gdiplus::Graphics& g, float x, float y, float w, float h) {
    const float gap = 22.0f;
    const float leftW = std::min(430.0f, w * 0.52f);
    const float rightX = x + leftW + gap;
    const float rightW = w - leftW - gap;
    const float totalColH = std::max(468.0f, h);

    // Left Card: Admin PIN Form
    theme::drawCard(g, {x, y, leftW, totalColH}, 14.0f, theme::BgCard(), theme::BorderSubtle(), true);
    theme::drawText(g, L"Administrator Access", {x + 24.0f, y + 20.0f, leftW - 48.0f, 24.0f},
                    16.0f, theme::TextPrimary(), true);
    theme::drawText(g, L"Manage users, create accounts, compare, unlock, and review logs.",
                    {x + 24.0f, y + 46.0f, leftW - 48.0f, 36.0f}, 12.0f, theme::TextSecondary(),
                    false, Gdiplus::StringAlignmentNear, Gdiplus::StringAlignmentNear);

    // Right Card: Interactive PIN Keypad
    theme::drawCard(g, {rightX, y, rightW, totalColH}, 14.0f, theme::BgCard(), theme::BorderSubtle(), true);
    theme::drawText(g, L"PIN Keypad", {rightX + 24.0f, y + 18.0f, rightW - 48.0f, 24.0f},
                    16.0f, theme::TextPrimary(), true);
    theme::drawText(g, L"Click digits to enter the 4-digit Admin PIN.",
                    {rightX + 24.0f, y + 44.0f, rightW - 48.0f, 18.0f}, 12.0f, theme::TextSecondary());

    const std::string pinText = getEditText(pinInput_.hwnd);
    const float dotBarX = rightX + 24.0f;
    const float dotBarW = rightW - 48.0f;
    theme::drawCard(g, {dotBarX, y + 78.0f, dotBarW, 52.0f}, 10.0f, theme::BgCardAlt(), theme::BorderSubtle());

    const float dotSize = 13.0f;
    const float dotGap = 24.0f;
    const float totalDotsW = 4.0f * dotSize + 3.0f * dotGap;
    const float startDotX = dotBarX + (dotBarW - totalDotsW) / 2.0f;
    const float dotY = y + 78.0f + (52.0f - dotSize) / 2.0f;

    for (int i = 0; i < 4; ++i) {
        const bool filled = static_cast<std::size_t>(i) < pinText.size();
        const Gdiplus::RectF dotRect(startDotX + i * (dotSize + dotGap), dotY, dotSize, dotSize);
        if (filled) {
            Gdiplus::SolidBrush fillBrush(theme::AccentNavy());
            g.FillEllipse(&fillBrush, dotRect);
        } else {
            Gdiplus::Pen ringPen(theme::BorderInput(), 2.0f);
            g.DrawEllipse(&ringPen, dotRect);
        }
    }
}

void ATMWindow::drawAdminUsersPage(Gdiplus::Graphics& g, float x, float y, float w, float h) {
    const float gap = 20.0f;
    const float leftW = std::max(340.0f, w * 0.56f);
    const float rightX = x + leftW + gap;
    const float rightW = w - leftW - gap;
    const float cardH = std::max(444.0f, h);

    // Left Card: All Users List
    theme::drawCard(g, {x, y, leftW, cardH}, 14.0f, theme::BgCard(), theme::BorderSubtle(), true);
    const std::size_t totalUsers = atm_.getAccounts().size();
    theme::drawText(g, theme::toWide("All Users (" + std::to_string(totalUsers) + ")"),
                    {x + 20.0f, y + 16.0f, leftW - 170.0f, 24.0f}, 15.5f, theme::TextPrimary(), true);

    // Right Card: Edit Selected Account
    theme::drawCard(g, {rightX, y, rightW, cardH}, 14.0f, theme::BgCard(), theme::BorderSubtle(), true);
    const bank::Account* selAcc = atm_.findAccount(adminSelectedAccount_);
    if (selAcc) {
        theme::drawText(g, theme::toWide("Edit Account #" + selAcc->getAccountNumber()),
                        {rightX + 20.0f, y + 18.0f, rightW - 40.0f, 24.0f}, 15.5f, theme::TextPrimary(), true);
        const std::string statusStr = selAcc->getAccountType() + "  |  " +
                                      (selAcc->isLocked() ? "LOCKED" : "ACTIVE");
        theme::drawText(g, theme::toWide(statusStr),
                        {rightX + 20.0f, y + 44.0f, rightW - 40.0f, 20.0f}, 12.0f,
                        selAcc->isLocked() ? theme::AccentDanger() : theme::AccentEmerald(), true);
    } else {
        theme::drawText(g, L"Select a User to Edit",
                        {rightX + 20.0f, y + 18.0f, rightW - 40.0f, 24.0f}, 15.5f, theme::TextPrimary(), true);
    }
}

void ATMWindow::drawCreateAccountPage(Gdiplus::Graphics& g, float x, float y, float w, float /*h*/) {
    const float cardW = std::min(680.0f, w);
    theme::drawCard(g, {x, y, cardW, 444.0f}, 14.0f, theme::BgCard(), theme::BorderSubtle(), true);

    theme::drawText(g, L"1. Select Account Type", {x + 24.0f, y + 20.0f, cardW - 48.0f, 24.0f},
                    15.5f, theme::TextPrimary(), true);
    theme::drawText(g, L"Each account type applies its own balance and withdrawal policy.",
                    {x + 24.0f, y + 44.0f, cardW - 48.0f, 20.0f}, 12.0f, theme::TextSecondary());

    const std::wstring ruleText = createSavingsSelected_
        ? L"Savings Policy: 500.00 EGP minimum balance floor | 5.00% annual interest."
        : L"Checking Policy: 1,000.00 EGP overdraft credit | 35.00 EGP flat overdraft fee.";
    theme::drawCard(g, {x + 24.0f, y + 144.0f, cardW - 48.0f, 34.0f}, 8.0f,
                    theme::AccentRoyalSoft(), theme::BorderSubtle());
    theme::drawText(g, ruleText, {x + 36.0f, y + 144.0f, cardW - 72.0f, 34.0f},
                    12.0f, theme::AccentNavy(), true);
}

void ATMWindow::drawComparePage(Gdiplus::Graphics& g, float x, float y, float w, float h) {
    theme::drawCard(g, {x, y, w, 224.0f}, 14.0f, theme::BgCard(), theme::BorderSubtle(), true);
    theme::drawText(g, L"Select Two Accounts to Compare", {x + 24.0f, y + 18.0f, w - 48.0f, 26.0f},
                    16.0f, theme::TextPrimary(), true);
    theme::drawText(g, L"Compares account identity (==) and balance ordering (< and >).",
                    {x + 24.0f, y + 44.0f, w - 48.0f, 20.0f}, 12.0f, theme::TextSecondary());

    const float resY = y + 242.0f;
    const float resH = std::max(180.0f, h - 242.0f);
    theme::drawCard(g, {x, resY, w, resH}, 14.0f, theme::BgCard(), theme::BorderSubtle(), true);
    theme::drawText(g, L"Comparison Result", {x + 24.0f, resY + 18.0f, w - 48.0f, 24.0f},
                    15.5f, theme::AccentNavy(), true);

    if (compareReport_.empty()) {
        theme::drawText(g, L"Enter two account numbers (e.g. 1001 and 2001) and click Compare Accounts.",
                        {x + 24.0f, resY + 58.0f, w - 48.0f, 40.0f},
                        13.0f, theme::TextSecondary(), false,
                        Gdiplus::StringAlignmentNear, Gdiplus::StringAlignmentNear);
    } else {
        std::istringstream iss(compareReport_);
        std::string line;
        float lineY = resY + 56.0f;
        while (std::getline(iss, line)) {
            const bool highlight = (line.find("Identity") != std::string::npos ||
                                    line.find("Balance") != std::string::npos);
            theme::drawCard(g, {x + 24.0f, lineY, w - 48.0f, 34.0f}, 8.0f,
                            highlight ? theme::AccentRoyalSoft() : theme::BgCardAlt(),
                            highlight ? theme::AccentRoyal() : theme::BorderSubtle());
            theme::drawText(g, theme::toWide(line), {x + 36.0f, lineY, w - 72.0f, 34.0f},
                            12.5f, highlight ? theme::AccentNavy() : theme::TextSecondary(), highlight);
            lineY += 42.0f;
        }
    }
}

void ATMWindow::drawAdminUnlockPage(Gdiplus::Graphics& g, float x, float y, float w, float h) {
    const float cardW = std::min(620.0f, w);
    theme::drawCard(g, {x, y, cardW, 236.0f}, 14.0f, theme::BgCard(), theme::BorderSubtle(), true);
    theme::drawText(g, L"Unlock a Locked Account", {x + 24.0f, y + 18.0f, cardW - 48.0f, 26.0f},
                    16.0f, theme::TextPrimary(), true);
    theme::drawText(g, L"Accounts lock after 3 failed PIN attempts.",
                    {x + 24.0f, y + 44.0f, cardW - 48.0f, 20.0f}, 12.0f, theme::TextSecondary());

    const float listY = y + 252.0f;
    const float listH = std::max(140.0f, h - 252.0f);
    theme::drawCard(g, {x, listY, cardW, listH}, 14.0f, theme::BgCard(), theme::BorderSubtle(), true);
    theme::drawText(g, L"Locked Accounts", {x + 24.0f, listY + 12.0f, cardW - 48.0f, 22.0f},
                    13.5f, theme::AccentAmber(), true);

    bool anyLocked = false;
    for (const auto& accPtr : atm_.getAccounts()) {
        if (accPtr->isLocked()) {
            anyLocked = true;
            break;
        }
    }
    if (!anyLocked) {
        theme::drawText(g, L"All accounts are currently active.",
                        {x + 24.0f, listY + 46.0f, cardW - 48.0f, 26.0f}, 13.0f, theme::AccentEmerald());
    }
}

void ATMWindow::drawOverviewPage(Gdiplus::Graphics& g, float x, float y, float w, float h) {
    if (!activeAccount_) {
        return;
    }

    // 1. Hero Balance Card
    const Gdiplus::RectF heroRect(x, y, w, 168.0f);
    theme::drawCard(g, heroRect, 14.0f, theme::BgCard(), theme::BorderSubtle(), true);

    const bool isSavings = (activeAccount_->getAccountType() == "Savings");
    const Gdiplus::Color typeAccent = isSavings ? theme::AccentRoyal() : theme::AccentEmerald();

    theme::drawText(g, L"AVAILABLE BALANCE", {x + 24.0f, y + 20.0f, 300.0f, 20.0f},
                    11.0f, theme::TextSecondary(), true);

    const Gdiplus::Color balanceColor = activeAccount_->getBalance() < 0.0
        ? theme::AccentDanger()
        : theme::AccentNavy();
    theme::drawText(g, theme::toWide(bank::utils::formatCurrency(activeAccount_->getBalance())),
                    {x + 24.0f, y + 42.0f, w - 180.0f, 52.0f}, 34.0f, balanceColor, true,
                    Gdiplus::StringAlignmentNear, Gdiplus::StringAlignmentCenter, L"Consolas");

    // Status pill on top right
    theme::fillRoundedRect(g, {x + w - 140.0f, y + 20.0f, 116.0f, 28.0f}, 14.0f,
                           Gdiplus::Color(24, typeAccent.GetR(), typeAccent.GetG(), typeAccent.GetB()));
    theme::drawText(g, theme::toWide(activeAccount_->getAccountType() + " | Active"),
                    {x + w - 140.0f, y + 20.0f, 116.0f, 28.0f}, 11.0f, typeAccent, true,
                    Gdiplus::StringAlignmentCenter);

    // Account summary strip
    const std::string summary = formatAccountSummary(*activeAccount_);
    theme::drawCard(g, {x + 24.0f, y + 110.0f, w - 48.0f, 38.0f}, 8.0f,
                    theme::BgCardAlt(), theme::BorderSubtle());
    theme::drawText(g, theme::toWide(summary),
                    {x + 36.0f, y + 110.0f, w - 72.0f, 38.0f}, 12.0f, theme::TextSecondary(), false,
                    Gdiplus::StringAlignmentNear, Gdiplus::StringAlignmentCenter, L"Consolas");

    // 2. Bottom Grid: Left = Account Rules | Right = Recent Activity
    const float gridY = (w >= 640.0f) ? (y + 242.0f) : (y + 288.0f);
    const float gridH = std::max(180.0f, h - (gridY - y));
    const float leftW = std::min(300.0f, w * 0.36f);
    const float rightX = x + leftW + 18.0f;
    const float rightW = w - leftW - 18.0f;

    theme::drawCard(g, {x, gridY, leftW, gridH}, 14.0f, theme::BgCard(), theme::BorderSubtle(), true);
    theme::drawText(g, L"Account Details", {x + 20.0f, gridY + 16.0f, leftW - 40.0f, 24.0f},
                    14.5f, theme::TextPrimary(), true);

    auto drawSpecRow = [&](float rowY, const std::wstring& k, const std::wstring& v,
                           const Gdiplus::Color& vColor = theme::TextPrimary(), bool mono = false) {
        theme::drawText(g, k, {x + 20.0f, rowY, leftW * 0.48f, 22.0f}, 12.0f, theme::TextSecondary());
        theme::drawText(g, v, {x + leftW * 0.46f, rowY, leftW * 0.54f - 20.0f, 22.0f},
                        12.0f, vColor, true, Gdiplus::StringAlignmentFar, Gdiplus::StringAlignmentCenter,
                        mono ? L"Consolas" : L"Segoe UI");
    };

    float sy = gridY + 52.0f;
    drawSpecRow(sy, L"Account #", theme::toWide(activeAccount_->getAccountNumber()), theme::AccentNavy(), true);
    sy += 30.0f;
    drawSpecRow(sy, L"Holder", theme::toWide(activeAccount_->getAccountHolderName()));
    sy += 30.0f;

    if (auto* sav = dynamic_cast<bank::SavingsAccount*>(activeAccount_)) {
        drawSpecRow(sy, L"Min Balance", theme::toWide(bank::utils::formatCurrency(sav->getMinimumBalance())),
                    theme::AccentAmber(), true);
        sy += 30.0f;
        drawSpecRow(sy, L"Withdrawable", theme::toWide(bank::utils::formatCurrency(sav->getAvailableForWithdrawal())),
                    theme::AccentEmerald(), true);
        sy += 30.0f;
        std::ostringstream rateOss;
        rateOss << std::fixed << std::setprecision(2) << (sav->getAnnualInterestRate() * 100.0) << "% / yr";
        drawSpecRow(sy, L"Interest Rate", theme::toWide(rateOss.str()), theme::AccentRoyal(), true);
    } else if (auto* chk = dynamic_cast<bank::CheckingAccount*>(activeAccount_)) {
        drawSpecRow(sy, L"Overdraft Limit", theme::toWide(bank::utils::formatCurrency(chk->getOverdraftLimit())),
                    theme::AccentRoyal(), true);
        sy += 30.0f;
        drawSpecRow(sy, L"Overdraft Fee", theme::toWide(bank::utils::formatCurrency(chk->getOverdraftFee())),
                    theme::AccentAmber(), true);
        sy += 30.0f;
        drawSpecRow(sy, L"Available Funds", theme::toWide(bank::utils::formatCurrency(chk->getAvailableFunds())),
                    theme::AccentEmerald(), true);
    }

    // Right: Recent Mini-Statement preview
    theme::drawCard(g, {rightX, gridY, rightW, gridH}, 14.0f, theme::BgCard(), theme::BorderSubtle(), true);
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
    theme::drawCard(g, {x, y, cardW, 348.0f}, 14.0f, theme::BgCard(), theme::BorderSubtle(), true);

    theme::drawCard(g, {x + 24.0f, y + 22.0f, cardW - 48.0f, 70.0f}, 10.0f,
                    theme::BgCardAlt(), theme::BorderSubtle());
    theme::drawText(g, L"Current Balance", {x + 40.0f, y + 32.0f, 200.0f, 18.0f},
                    11.5f, theme::TextSecondary());
    theme::drawText(g, theme::toWide(bank::utils::formatCurrency(activeAccount_->getBalance())),
                    {x + 40.0f, y + 52.0f, cardW - 80.0f, 30.0f}, 22.0f, theme::AccentNavy(), true,
                    Gdiplus::StringAlignmentNear, Gdiplus::StringAlignmentCenter, L"Consolas");

    theme::drawText(g, L"QUICK AMOUNTS", {x + 24.0f, y + 184.0f, cardW - 48.0f, 18.0f},
                    11.0f, theme::TextSecondary(), true);
}

void ATMWindow::drawWithdrawPage(Gdiplus::Graphics& g, float x, float y, float w, float /*h*/) {
    if (!activeAccount_) {
        return;
    }
    const float cardW = std::min(660.0f, w);
    theme::drawCard(g, {x, y, cardW, 368.0f}, 14.0f, theme::BgCard(), theme::BorderSubtle(), true);

    theme::drawCard(g, {x + 24.0f, y + 22.0f, cardW - 48.0f, 88.0f}, 10.0f,
                    theme::BgCardAlt(), theme::BorderSubtle());
    theme::drawText(g, L"Current Balance", {x + 40.0f, y + 30.0f, 200.0f, 18.0f},
                    11.5f, theme::TextSecondary());
    theme::drawText(g, theme::toWide(bank::utils::formatCurrency(activeAccount_->getBalance())),
                    {x + 40.0f, y + 48.0f, 280.0f, 28.0f}, 21.0f, theme::AccentNavy(), true,
                    Gdiplus::StringAlignmentNear, Gdiplus::StringAlignmentCenter, L"Consolas");

    std::wstring policyLine;
    Gdiplus::Color policyColor = theme::AccentRoyal();
    if (auto* sav = dynamic_cast<bank::SavingsAccount*>(activeAccount_)) {
        policyLine = theme::toWide("Max withdrawable: " +
                                   bank::utils::formatCurrency(sav->getAvailableForWithdrawal()) +
                                   " (Min balance floor: " +
                                   bank::utils::formatCurrency(sav->getMinimumBalance()) + ")");
        policyColor = theme::AccentEmerald();
    } else if (auto* chk = dynamic_cast<bank::CheckingAccount*>(activeAccount_)) {
        policyLine = theme::toWide("Available with overdraft: " +
                                   bank::utils::formatCurrency(chk->getAvailableFunds()) +
                                   " | Overdraft fee: " +
                                   bank::utils::formatCurrency(chk->getOverdraftFee()));
        policyColor = theme::AccentAmber();
    }
    theme::drawText(g, policyLine, {x + 40.0f, y + 80.0f, cardW - 80.0f, 22.0f}, 12.0f, policyColor, false);

    theme::drawText(g, L"QUICK AMOUNTS", {x + 24.0f, y + 202.0f, cardW - 48.0f, 18.0f},
                    11.0f, theme::TextSecondary(), true);
}

void ATMWindow::drawTransferPage(Gdiplus::Graphics& g, float x, float y, float w, float /*h*/) {
    if (!activeAccount_) {
        return;
    }
    const float cardW = std::min(680.0f, w);
    theme::drawCard(g, {x, y, cardW, 472.0f}, 14.0f, theme::BgCard(), theme::BorderSubtle(), true);

    theme::drawCard(g, {x + 24.0f, y + 20.0f, cardW - 48.0f, 66.0f}, 10.0f,
                    theme::BgCardAlt(), theme::BorderSubtle());
    theme::drawText(g, theme::toWide("From Account #" + activeAccount_->getAccountNumber() +
                                     " (" + activeAccount_->getAccountType() + ")"),
                    {x + 40.0f, y + 28.0f, cardW - 80.0f, 18.0f}, 12.0f, theme::TextSecondary());
    theme::drawText(g, theme::toWide("Balance: " + bank::utils::formatCurrency(activeAccount_->getBalance())),
                    {x + 40.0f, y + 48.0f, cardW - 80.0f, 28.0f}, 19.0f, theme::AccentNavy(), true,
                    Gdiplus::StringAlignmentNear, Gdiplus::StringAlignmentCenter, L"Consolas");

    theme::drawText(g, L"QUICK SELECT DESTINATION", {x + 24.0f, y + 390.0f, cardW - 48.0f, 20.0f},
                    11.0f, theme::TextSecondary(), true);
}

void ATMWindow::drawMiniStatementPage(Gdiplus::Graphics& g, float x, float y, float w, float h) {
    if (!activeAccount_) {
        return;
    }
    theme::drawCard(g, {x, y, w, h}, 14.0f, theme::BgCard(), theme::BorderSubtle(), true);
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

    const bool showDetails = (area.Width >= 560.0f);
    const float colTsW = showDetails ? area.Width * 0.22f : area.Width * 0.28f;
    const float colTypeW = showDetails ? area.Width * 0.17f : area.Width * 0.23f;
    const float colAmtW = showDetails ? area.Width * 0.17f : area.Width * 0.24f;
    const float colBalW = showDetails ? area.Width * 0.18f : area.Width * 0.25f;
    const float colDetX = area.X + colTsW + colTypeW + colAmtW + colBalW;
    const float colDetW = std::max(0.0f, area.X + area.Width - colDetX - 8.0f);

    theme::drawText(g, L"TIMESTAMP", {area.X + 10.0f, area.Y, colTsW - 10.0f, headerH},
                    10.5f, theme::TextSecondary(), true);
    theme::drawText(g, L"TYPE", {area.X + colTsW, area.Y, colTypeW, headerH},
                    10.5f, theme::TextSecondary(), true);
    theme::drawText(g, L"AMOUNT", {area.X + colTsW + colTypeW, area.Y, colAmtW - 10.0f, headerH},
                    10.5f, theme::TextSecondary(), true, Gdiplus::StringAlignmentFar);
    theme::drawText(g, L"BALANCE", {area.X + colTsW + colTypeW + colAmtW, area.Y, colBalW - 10.0f, headerH},
                    10.5f, theme::TextSecondary(), true, Gdiplus::StringAlignmentFar);
    if (showDetails && colDetW > 60.0f) {
        theme::drawText(g, L"DETAILS", {colDetX + 8.0f, area.Y, colDetW, headerH},
                        10.5f, theme::TextSecondary(), true);
    }

    if (records.empty()) {
        theme::drawText(g, L"No transactions recorded yet.",
                        {area.X + 12.0f, area.Y + headerH + 20.0f, area.Width - 24.0f, 28.0f},
                        13.0f, theme::TextSecondary());
        return;
    }

    const float rowH = std::min(38.0f, std::max(28.0f, (area.Height - headerH - 8.0f) / static_cast<float>(maxRows)));
    float ry = area.Y + headerH + 6.0f;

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
                        11.0f, theme::TextSecondary(), false, Gdiplus::StringAlignmentNear,
                        Gdiplus::StringAlignmentCenter, L"Consolas");

        theme::fillRoundedRect(g, {area.X + colTsW, ry + (rowH - 22.0f) / 2.0f, std::max(44.0f, colTypeW - 10.0f), 22.0f}, 6.0f,
                               Gdiplus::Color(24, typeCol.GetR(), typeCol.GetG(), typeCol.GetB()));
        theme::drawText(g, theme::toWide(rec.type),
                        {area.X + colTsW, ry + (rowH - 22.0f) / 2.0f, std::max(44.0f, colTypeW - 10.0f), 22.0f},
                        10.0f, typeCol, true, Gdiplus::StringAlignmentCenter);

        theme::drawText(g, theme::toWide(bank::utils::formatCurrency(rec.amount)),
                        {area.X + colTsW + colTypeW, ry, colAmtW - 10.0f, rowH},
                        11.5f, theme::TextPrimary(), true, Gdiplus::StringAlignmentFar,
                        Gdiplus::StringAlignmentCenter, L"Consolas");

        theme::drawText(g, theme::toWide(bank::utils::formatCurrency(rec.balanceAfter)),
                        {area.X + colTsW + colTypeW + colAmtW, ry, colBalW - 10.0f, rowH},
                        11.5f, rec.balanceAfter < 0.0 ? theme::AccentDanger() : theme::TextSecondary(),
                        false, Gdiplus::StringAlignmentFar, Gdiplus::StringAlignmentCenter, L"Consolas");

        if (showDetails && colDetW > 60.0f) {
            std::string displayDetails = rec.details;
            for (const std::string prefix : {"From #", "To #"}) {
                if (displayDetails.rfind(prefix, 0) == 0) {
                    const std::size_t idStart = prefix.size();
                    const std::size_t idEnd = displayDetails.find(' ', idStart);
                    const std::string accNum = displayDetails.substr(
                        idStart, idEnd == std::string::npos ? std::string::npos : idEnd - idStart);
                    if (const auto* peer = atm_.findAccount(accNum)) {
                        const std::string verb = (prefix == "From #") ? "From " : "To ";
                        const std::string suffix = (idEnd == std::string::npos) ? "" : displayDetails.substr(idEnd);
                        displayDetails = verb + peer->getAccountHolderName() + " (#" + accNum + ")" + suffix;
                    }
                    break;
                }
            }
            theme::drawText(g, theme::toWide(displayDetails), {colDetX + 8.0f, ry, colDetW, rowH},
                            11.5f, theme::TextSecondary());
        }
        ry += rowH;
    }
}

void ATMWindow::drawSavingsInterestPage(Gdiplus::Graphics& g, float x, float y, float w, float /*h*/) {
    auto* sav = dynamic_cast<bank::SavingsAccount*>(activeAccount_);
    if (!sav) {
        theme::drawCard(g, {x, y, std::min(640.0f, w), 170.0f}, 14.0f, theme::BgCard(), theme::BorderSubtle(), true);
        theme::drawText(g, L"Checking Account Active", {x + 24.0f, y + 24.0f, 400.0f, 26.0f},
                        16.5f, theme::AccentAmber(), true);
        theme::drawText(g,
                        L"Interest calculation applies to Savings accounts only.\n"
                        L"Checking accounts include a 1,000.00 EGP overdraft credit limit.",
                        {x + 24.0f, y + 62.0f, std::min(580.0f, w - 48.0f), 72.0f},
                        13.0f, theme::TextSecondary(), false,
                        Gdiplus::StringAlignmentNear, Gdiplus::StringAlignmentNear);
        return;
    }

    // Summary Strip
    theme::drawCard(g, {x, y, w, 92.0f}, 14.0f, theme::BgCard(), theme::BorderSubtle(), true);
    theme::drawText(g, L"CURRENT SAVINGS BALANCE", {x + 24.0f, y + 18.0f, 260.0f, 18.0f},
                    11.0f, theme::TextSecondary(), true);
    theme::drawText(g, theme::toWide(bank::utils::formatCurrency(sav->getBalance())),
                    {x + 24.0f, y + 38.0f, 320.0f, 36.0f}, 26.0f, theme::AccentNavy(), true,
                    Gdiplus::StringAlignmentNear, Gdiplus::StringAlignmentCenter, L"Consolas");

    std::ostringstream rateStr;
    rateStr << std::fixed << std::setprecision(2) << (sav->getAnnualInterestRate() * 100.0) << "% APR";
    theme::drawText(g, L"ANNUAL INTEREST RATE", {x + w - 240.0f, y + 18.0f, 216.0f, 18.0f},
                    11.0f, theme::TextSecondary(), true, Gdiplus::StringAlignmentFar);
    theme::drawText(g, theme::toWide(rateStr.str()), {x + w - 240.0f, y + 38.0f, 216.0f, 36.0f},
                    24.0f, theme::AccentRoyal(), true, Gdiplus::StringAlignmentFar,
                    Gdiplus::StringAlignmentCenter, L"Consolas");

    const float gap = 20.0f;
    const float halfW = (w - gap) / 2.0f;
    const float cardY = y + 114.0f;
    const float cardH = 212.0f;

    // Monthly Card
    theme::drawCard(g, {x, cardY, halfW, cardH}, 14.0f, theme::BgCard(), theme::BorderSubtle(), true);
    theme::drawText(g, L"Projected Monthly Interest", {x + 24.0f, cardY + 22.0f, halfW - 48.0f, 24.0f},
                    15.0f, theme::TextPrimary(), true);
    theme::drawText(g, L"1 / 12 of annual yield on current balance",
                    {x + 24.0f, cardY + 46.0f, halfW - 48.0f, 18.0f}, 12.0f, theme::TextSecondary());
    theme::drawText(g, theme::toWide("+ " + bank::utils::formatCurrency(sav->calculateProjectedInterest(1.0 / 12.0))),
                    {x + 24.0f, cardY + 78.0f, halfW - 48.0f, 40.0f}, 24.0f, theme::AccentRoyal(), true,
                    Gdiplus::StringAlignmentNear, Gdiplus::StringAlignmentCenter, L"Consolas");

    // Annual Card
    const float rx = x + halfW + gap;
    theme::drawCard(g, {rx, cardY, halfW, cardH}, 14.0f, theme::BgCard(), theme::BorderSubtle(), true);
    theme::drawText(g, L"Projected Annual Interest", {rx + 24.0f, cardY + 22.0f, halfW - 48.0f, 24.0f},
                    15.0f, theme::TextPrimary(), true);
    theme::drawText(g, L"Full 1-year yield credited immediately",
                    {rx + 24.0f, cardY + 46.0f, halfW - 48.0f, 18.0f}, 12.0f, theme::TextSecondary());
    theme::drawText(g, theme::toWide("+ " + bank::utils::formatCurrency(sav->calculateProjectedInterest(1.0))),
                    {rx + 24.0f, cardY + 78.0f, halfW - 48.0f, 40.0f}, 24.0f, theme::AccentEmerald(), true,
                    Gdiplus::StringAlignmentNear, Gdiplus::StringAlignmentCenter, L"Consolas");
}

void ATMWindow::drawAuditLogPage(Gdiplus::Graphics& g, float x, float y, float w, float h) {
    theme::drawCard(g, {x, y, w, h}, 14.0f, theme::BgCard(), theme::BorderSubtle(), true);

    const float listX = x + 18.0f;
    const float listY = y + 66.0f;
    const float listW = w - 36.0f;
    const float listH = h - 84.0f;
    theme::drawCard(g, {listX, listY, listW, listH}, 10.0f, theme::BgCardAlt(), theme::BorderSubtle());

    if (auditLines_.empty()) {
        theme::drawText(g, L"No matching audit log entries found.",
                        {listX + 16.0f, listY + 18.0f, listW - 32.0f, 26.0f}, 13.0f, theme::TextSecondary());
        return;
    }

    const float rowH = 26.0f;
    const int visibleRows = getAuditVisibleRows();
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
            theme::fillRoundedRect(g, {listX + 6.0f, ry, listW - 12.0f, rowH}, 4.0f, theme::BgCard());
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
                        12.0f, isFocused ? theme::AccentNavy() : theme::TextSecondary(), true);

        theme::fillRoundedRect(g, box->boxRect, 8.0f, theme::BgInput());
        theme::drawRoundedRect(g, box->boxRect, 8.0f,
                               isFocused ? theme::BorderActive() : theme::BorderInput(),
                               isFocused ? 1.8f : 1.0f);
    }
}

void ATMWindow::drawButtons(Gdiplus::Graphics& g) {
    for (const auto& btn : buttons_) {
        const bool hovered = btn.enabled && (btn.id == hoveredButtonId_);
        const bool pressed = btn.enabled && (btn.id == pressedButtonId_);

        Gdiplus::Color fill = theme::BgCard();
        Gdiplus::Color border = theme::BorderInput();
        Gdiplus::Color textColor = theme::TextPrimary();
        float radius = 9.0f;
        float fontSize = 13.5f;
        bool bold = true;
        Gdiplus::StringAlignment align = Gdiplus::StringAlignmentCenter;

        switch (btn.style) {
            case ButtonStyle::Primary:
                fill = pressed ? theme::AccentNavyPressed()
                               : (hovered ? theme::AccentNavyHover() : theme::AccentNavy());
                border = fill;
                textColor = theme::TextOnDark();
                break;
            case ButtonStyle::Royal:
                fill = pressed ? theme::AccentNavy()
                               : (hovered ? theme::AccentRoyalHover() : theme::AccentRoyal());
                border = fill;
                textColor = theme::TextOnDark();
                break;
            case ButtonStyle::Danger:
                fill = pressed ? theme::AccentDangerHover()
                               : (hovered ? theme::AccentDanger() : Gdiplus::Color(255, 254, 242, 242));
                border = theme::AccentDanger();
                textColor = (hovered || pressed) ? theme::TextOnDark() : theme::AccentDanger();
                break;
            case ButtonStyle::Secondary:
                fill = pressed ? theme::BgCanvas() : (hovered ? theme::BgCardAlt() : theme::BgCard());
                border = hovered ? theme::AccentRoyal() : theme::BorderInput();
                textColor = hovered ? theme::AccentNavy() : theme::TextPrimary();
                break;
            case ButtonStyle::Nav:
                fill = btn.active ? theme::BgSidebarCard()
                                  : (hovered ? theme::BgSidebarHover() : Gdiplus::Color(0, 0, 0, 0));
                border = Gdiplus::Color(0, 0, 0, 0);
                textColor = btn.active ? theme::TextOnDark()
                                       : (hovered ? theme::TextOnDark() : theme::TextOnDarkMuted());
                align = Gdiplus::StringAlignmentNear;
                fontSize = 13.5f;
                break;
            case ButtonStyle::Keypad:
                fill = pressed ? theme::AccentNavy()
                               : (hovered ? theme::AccentRoyalSoft() : theme::BgCardAlt());
                border = hovered ? theme::AccentRoyal() : theme::BorderInput();
                textColor = pressed ? theme::TextOnDark() : theme::AccentNavy();
                fontSize = 19.0f;
                radius = 10.0f;
                break;
            case ButtonStyle::Chip:
                fill = pressed ? theme::AccentRoyalSoft()
                               : (hovered ? theme::AccentRoyalSoft() : theme::BgCardAlt());
                border = hovered ? theme::AccentRoyal() : theme::BorderSubtle();
                textColor = hovered ? theme::AccentRoyal() : theme::TextSecondary();
                fontSize = 12.0f;
                bold = false;
                radius = 8.0f;
                break;
        }

        if (!btn.enabled) {
            fill = theme::BgCardAlt();
            border = theme::BorderSubtle();
            textColor = theme::TextMuted();
        }

        theme::fillRoundedRect(g, btn.rect, radius, fill);
        if (border.GetA() > 0) {
            theme::drawRoundedRect(g, btn.rect, radius, border, btn.active ? 1.4f : 1.0f);
        }
        if (btn.style == ButtonStyle::Nav && btn.active) {
            theme::fillRoundedRect(g, {btn.rect.X, btn.rect.Y + 8.0f, 3.5f, btn.rect.Height - 16.0f},
                                   2.0f, theme::AccentSky());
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
