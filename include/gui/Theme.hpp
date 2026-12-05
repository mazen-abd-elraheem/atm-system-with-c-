#ifndef BANK_ATM_GUI_THEME_HPP
#define BANK_ATM_GUI_THEME_HPP

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>

#include <string>

namespace bank::gui::theme {

// Ultra-Clean White & Navy Blue Fintech Palette (ARGB)
inline Gdiplus::Color BgCanvas()       { return Gdiplus::Color(255, 244, 247, 251); } // #F4F7FB
inline Gdiplus::Color BgSidebar()      { return Gdiplus::Color(255, 10, 25, 47); }    // #0A192F (Deep Navy)
inline Gdiplus::Color BgSidebarCard()  { return Gdiplus::Color(255, 17, 36, 64); }    // #112440
inline Gdiplus::Color BgSidebarHover() { return Gdiplus::Color(255, 22, 46, 82); }    // #162E52
inline Gdiplus::Color BgCard()         { return Gdiplus::Color(255, 255, 255, 255); } // #FFFFFF
inline Gdiplus::Color BgCardAlt()      { return Gdiplus::Color(255, 248, 250, 253); } // #F8FAFD
inline Gdiplus::Color BgInput()        { return Gdiplus::Color(255, 255, 255, 255); } // #FFFFFF
inline Gdiplus::Color BgTableRowAlt()  { return Gdiplus::Color(255, 248, 250, 252); } // #F8FAFC

inline Gdiplus::Color BorderSubtle()   { return Gdiplus::Color(255, 226, 232, 240); } // #E2E8F0
inline Gdiplus::Color BorderInput()    { return Gdiplus::Color(255, 203, 213, 225); } // #CBD5E1
inline Gdiplus::Color BorderActive()   { return Gdiplus::Color(255, 29, 78, 216); }   // #1D4ED8
inline Gdiplus::Color CardShadow()     { return Gdiplus::Color(14, 15, 23, 42); }    // Subtle 5% navy shadow

inline Gdiplus::Color AccentNavy()         { return Gdiplus::Color(255, 15, 41, 74); }   // #0F294A
inline Gdiplus::Color AccentNavyHover()    { return Gdiplus::Color(255, 22, 58, 102); }  // #163A66
inline Gdiplus::Color AccentNavyPressed()  { return Gdiplus::Color(255, 9, 27, 51); }    // #091B33
inline Gdiplus::Color AccentRoyal()        { return Gdiplus::Color(255, 29, 78, 216); }  // #1D4ED8
inline Gdiplus::Color AccentRoyalHover()   { return Gdiplus::Color(255, 30, 64, 175); }  // #1E40AF
inline Gdiplus::Color AccentRoyalSoft()    { return Gdiplus::Color(255, 239, 246, 255); }// #EFF6FF
inline Gdiplus::Color AccentSky()          { return Gdiplus::Color(255, 96, 165, 250); } // #60A5FA

inline Gdiplus::Color AccentEmerald()      { return Gdiplus::Color(255, 5, 150, 105); }  // #059669
inline Gdiplus::Color AccentEmeraldHover() { return Gdiplus::Color(255, 4, 120, 87); }   // #047857
inline Gdiplus::Color AccentAmber()        { return Gdiplus::Color(255, 217, 119, 6); }  // #D97706
inline Gdiplus::Color AccentDanger()       { return Gdiplus::Color(255, 220, 38, 38); }  // #DC2626
inline Gdiplus::Color AccentDangerHover()  { return Gdiplus::Color(255, 185, 28, 28); }  // #B91C1C

inline Gdiplus::Color TextPrimary()    { return Gdiplus::Color(255, 15, 23, 42); }    // #0F172A
inline Gdiplus::Color TextSecondary()  { return Gdiplus::Color(255, 71, 85, 105); }   // #475569
inline Gdiplus::Color TextMuted()      { return Gdiplus::Color(255, 148, 163, 184); } // #94A3B8
inline Gdiplus::Color TextOnDark()     { return Gdiplus::Color(255, 248, 250, 252); } // #F8FAFC
inline Gdiplus::Color TextOnDarkMuted(){ return Gdiplus::Color(255, 148, 163, 184); } // #94A3B8

inline constexpr COLORREF kInputBgRef   = RGB(255, 255, 255);
inline constexpr COLORREF kInputTextRef = RGB(15, 23, 42);

inline std::wstring toWide(const std::string& utf8) {
    if (utf8.empty()) {
        return {};
    }
    const int needed = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), static_cast<int>(utf8.size()), nullptr, 0);
    if (needed <= 0) {
        return std::wstring(utf8.begin(), utf8.end());
    }
    std::wstring result(static_cast<std::size_t>(needed), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), static_cast<int>(utf8.size()), result.data(), needed);
    return result;
}

inline std::string toUtf8(const std::wstring& wide) {
    if (wide.empty()) {
        return {};
    }
    const int needed = WideCharToMultiByte(
        CP_UTF8, 0, wide.c_str(), static_cast<int>(wide.size()), nullptr, 0, nullptr, nullptr);
    if (needed <= 0) {
        return {};
    }
    std::string result(static_cast<std::size_t>(needed), '\0');
    WideCharToMultiByte(
        CP_UTF8, 0, wide.c_str(), static_cast<int>(wide.size()), result.data(), needed, nullptr, nullptr);
    return result;
}

inline void addRoundedRectPath(Gdiplus::GraphicsPath& path,
                               const Gdiplus::RectF& rect,
                               float radius) {
    const float d = radius * 2.0f;
    if (d <= 0.0f) {
        path.AddRectangle(rect);
        return;
    }
    path.AddArc(rect.X, rect.Y, d, d, 180.0f, 90.0f);
    path.AddArc(rect.X + rect.Width - d, rect.Y, d, d, 270.0f, 90.0f);
    path.AddArc(rect.X + rect.Width - d, rect.Y + rect.Height - d, d, d, 0.0f, 90.0f);
    path.AddArc(rect.X, rect.Y + rect.Height - d, d, d, 90.0f, 90.0f);
    path.CloseFigure();
}

inline void fillRoundedRect(Gdiplus::Graphics& g,
                            const Gdiplus::RectF& rect,
                            float radius,
                            const Gdiplus::Color& fillColor) {
    Gdiplus::GraphicsPath path;
    addRoundedRectPath(path, rect, radius);
    Gdiplus::SolidBrush brush(fillColor);
    g.FillPath(&brush, &path);
}

inline void drawRoundedRect(Gdiplus::Graphics& g,
                            const Gdiplus::RectF& rect,
                            float radius,
                            const Gdiplus::Color& strokeColor,
                            float strokeWidth = 1.0f) {
    Gdiplus::GraphicsPath path;
    addRoundedRectPath(path, rect, radius);
    Gdiplus::Pen pen(strokeColor, strokeWidth);
    g.DrawPath(&pen, &path);
}

inline void drawCard(Gdiplus::Graphics& g,
                     const Gdiplus::RectF& rect,
                     float radius = 12.0f,
                     const Gdiplus::Color& fillColor = BgCard(),
                     const Gdiplus::Color& borderColor = BorderSubtle(),
                     bool shadow = false) {
    if (shadow) {
        fillRoundedRect(g, {rect.X, rect.Y + 2.0f, rect.Width, rect.Height}, radius,
                        Gdiplus::Color(10, 15, 23, 42));
        fillRoundedRect(g, {rect.X, rect.Y + 4.0f, rect.Width, rect.Height}, radius,
                        Gdiplus::Color(6, 15, 23, 42));
    }
    fillRoundedRect(g, rect, radius, fillColor);
    drawRoundedRect(g, rect, radius, borderColor, 1.0f);
}

inline void drawText(Gdiplus::Graphics& g,
                     const std::wstring& text,
                     const Gdiplus::RectF& bounds,
                     float fontSize,
                     const Gdiplus::Color& color,
                     bool bold = false,
                     Gdiplus::StringAlignment hAlign = Gdiplus::StringAlignmentNear,
                     Gdiplus::StringAlignment vAlign = Gdiplus::StringAlignmentCenter,
                     const wchar_t* familyName = L"Segoe UI") {
    Gdiplus::FontFamily family(familyName);
    Gdiplus::Font font(&family, fontSize, bold ? Gdiplus::FontStyleBold : Gdiplus::FontStyleRegular,
                       Gdiplus::UnitPixel);
    Gdiplus::SolidBrush brush(color);
    Gdiplus::StringFormat fmt;
    fmt.SetAlignment(hAlign);
    fmt.SetLineAlignment(vAlign);
    fmt.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
    g.DrawString(text.c_str(), -1, &font, bounds, &fmt, &brush);
}

} // namespace bank::gui::theme

#endif // BANK_ATM_GUI_THEME_HPP
