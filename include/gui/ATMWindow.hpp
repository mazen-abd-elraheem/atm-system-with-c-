#ifndef BANK_ATM_GUI_ATM_WINDOW_HPP
#define BANK_ATM_GUI_ATM_WINDOW_HPP

#include "ATM.hpp"
#include "gui/Theme.hpp"

#include <functional>
#include <string>
#include <vector>

namespace bank::gui {

/**
 * @brief Native Win32 + GDI+ desktop GUI window for the Bank Account & ATM Simulator.
 *        Renders a clean white and navy blue interface and delegates all domain logic to bank::ATM.
 */
class ATMWindow {
public:
    explicit ATMWindow(bank::ATM& atm);
    ~ATMWindow();

    ATMWindow(const ATMWindow&) = delete;
    ATMWindow& operator=(const ATMWindow&) = delete;

    bool create(HINSTANCE instance, int showCommand);
    int runMessageLoop();

private:
    enum class Page {
        Login,
        AdminLogin,
        AdminUsers,
        CreateAccount,
        CompareAccounts,
        AdminUnlock,
        Overview,
        Deposit,
        Withdraw,
        Transfer,
        MiniStatement,
        SavingsInterest,
        AuditLog
    };

    enum class ButtonStyle {
        Primary,    // Deep Navy filled
        Secondary,  // Crisp white with subtle border
        Royal,      // Royal Blue accent
        Danger,     // Red outline / filled
        Nav,        // Sidebar navigation item
        Keypad,     // Numeric PIN keypad button
        Chip        // Quick amount / demo pill
    };

    struct LayoutMetrics {
        float sideW = 240.0f;
        float contentX = 264.0f;
        float contentW = 800.0f;
        float contentY = 120.0f;
        float contentH = 580.0f;
        bool hasToast = false;
    };

    enum class ToastLevel {
        None,
        Info,
        Success,
        Warning,
        Error
    };

    struct UiButton {
        int id = 0;
        Gdiplus::RectF rect{};
        std::wstring label;
        ButtonStyle style = ButtonStyle::Secondary;
        bool active = false;
        bool enabled = true;
        std::function<void()> onClick;
    };

    struct InputFieldBox {
        HWND hwnd = nullptr;
        Gdiplus::RectF boxRect{};
        std::wstring label;
        std::wstring placeholder;
        bool isPassword = false;
        bool visible = false;
    };

    enum class AuditFilter {
        All,
        FailedOnly,
        CurrentAccount
    };

    // Win32 message dispatch
    static LRESULT CALLBACK windowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    static LRESULT CALLBACK editSubclassProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam,
                                             UINT_PTR subclassId, DWORD_PTR refData);
    LRESULT handleMessage(UINT msg, WPARAM wParam, LPARAM lParam);

    // Lifecycle & controls
    void createFontsAndBrushes();
    void destroyFontsAndBrushes();
    void createChildInputs();
    HWND createStyledEdit(int controlId, bool password = false, int maxChars = 64);
    void enableDarkTitleBar();

    // Navigation & state
    float logicalWidth() const { return static_cast<float>(clientWidth_) / dpiScale_; }
    float logicalHeight() const { return static_cast<float>(clientHeight_) / dpiScale_; }
    LayoutMetrics getLayoutMetrics() const;
    int getAuditVisibleRows() const;
    void setPage(Page page, bool clearToast = true);
    void setToast(ToastLevel level, const std::string& message);
    void clearInputs();
    void rebuildInteractiveLayout();
    void hideAllInputs();
    void placeInput(InputFieldBox& field, const Gdiplus::RectF& boxRect,
                    const std::wstring& label, const std::wstring& placeholder);
    void focusFirstVisibleInput();
    void focusNextVisibleInput(HWND current, bool reverse);

    // Input reading / writing
    static std::string getEditText(HWND edit);
    static void setEditText(HWND edit, const std::string& text);
    void appendPinDigit(char digit);
    void backspacePinDigit();
    void clearPinDigits();

    // Actions (all delegate to bank::ATM with full try/catch)
    void submitCurrentPage();
    void handleLoginSubmit();
    void handleAdminLoginSubmit();
    void handleAdminLogout();
    void selectAdminEditAccount(const std::string& accNum);
    void handleAdminSaveEditSubmit();
    void handleAdminToggleLock();
    void handleCreateAccountSubmit();
    void handleCompareSubmit();
    void handleAdminUnlockSubmit();
    void handleDepositSubmit();
    void handleWithdrawSubmit();
    void handleTransferSubmit();
    void handleApplyInterest(double fractionOfYear, const std::string& periodName);
    void handleLogout();
    void refreshAuditLines();

    // Rendering
    void paint(HDC hdc);
    void drawSidebar(Gdiplus::Graphics& g, float width, float height);
    void drawHeaderAndToast(Gdiplus::Graphics& g, float contentX, float contentW);
    void drawPageContent(Gdiplus::Graphics& g, float contentX, float contentY,
                         float contentW, float contentH);
    void drawLoginPage(Gdiplus::Graphics& g, float x, float y, float w, float h);
    void drawAdminLoginPage(Gdiplus::Graphics& g, float x, float y, float w, float h);
    void drawAdminUsersPage(Gdiplus::Graphics& g, float x, float y, float w, float h);
    void drawCreateAccountPage(Gdiplus::Graphics& g, float x, float y, float w, float h);
    void drawComparePage(Gdiplus::Graphics& g, float x, float y, float w, float h);
    void drawAdminUnlockPage(Gdiplus::Graphics& g, float x, float y, float w, float h);
    void drawOverviewPage(Gdiplus::Graphics& g, float x, float y, float w, float h);
    void drawDepositPage(Gdiplus::Graphics& g, float x, float y, float w, float h);
    void drawWithdrawPage(Gdiplus::Graphics& g, float x, float y, float w, float h);
    void drawTransferPage(Gdiplus::Graphics& g, float x, float y, float w, float h);
    void drawMiniStatementPage(Gdiplus::Graphics& g, float x, float y, float w, float h);
    void drawSavingsInterestPage(Gdiplus::Graphics& g, float x, float y, float w, float h);
    void drawAuditLogPage(Gdiplus::Graphics& g, float x, float y, float w, float h);
    void drawButtons(Gdiplus::Graphics& g);
    void drawInputBoxes(Gdiplus::Graphics& g);
    void drawMiniStatementTable(Gdiplus::Graphics& g, const Gdiplus::RectF& area,
                                const std::vector<bank::TransactionRecord>& records,
                                std::size_t maxRows);

    // Hit testing
    int hitTestButton(int x, int y) const;
    void addButton(const Gdiplus::RectF& rect, const std::wstring& label,
                   ButtonStyle style, std::function<void()> onClick,
                   bool active = false, bool enabled = true);

    bank::ATM& atm_;
    bank::Account* activeAccount_ = nullptr;
    bool adminAuthenticated_ = false;
    std::string adminSelectedAccount_;
    int usersScrollOffset_ = 0;

    HWND hwnd_ = nullptr;
    HINSTANCE instance_ = nullptr;
    HFONT inputFont_ = nullptr;
    HFONT pinFont_ = nullptr;
    HBRUSH inputBgBrush_ = nullptr;

    int clientWidth_ = 1160;
    int clientHeight_ = 730;
    float dpiScale_ = 1.0f;

    Page currentPage_ = Page::Login;
    bool createSavingsSelected_ = true;

    ToastLevel toastLevel_ = ToastLevel::None;
    std::string toastMessage_;

    std::string compareReport_;
    std::vector<std::string> auditLines_;
    AuditFilter auditFilter_ = AuditFilter::All;
    int auditScrollOffset_ = 0;

    int hoveredButtonId_ = -1;
    int pressedButtonId_ = -1;
    bool mouseTracking_ = false;
    int nextButtonId_ = 1;

    std::vector<UiButton> buttons_;

    // Reusable native EDIT controls styled cleanly for dark mode
    InputFieldBox input1_;
    InputFieldBox input2_;
    InputFieldBox input3_;
    InputFieldBox input4_;
    InputFieldBox pinInput_;
};

} // namespace bank::gui

#endif // BANK_ATM_GUI_ATM_WINDOW_HPP
