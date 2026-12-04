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

// Modern Dark Fintech / ATM Palette (ARGB)
inline Gdiplus::Color BgCanvas()       { return Gdiplus::Color(255, 11, 17, 32); }   // #0B1120
inline Gdiplus::Color BgSidebar()      { return Gdiplus::Color(255, 15, 23, 42); }   // #0F172A
inline Gdiplus::Color BgCard()         { return Gdiplus::Color(255, 21, 31, 50); }   // #151F32
inline Gdiplus::Color BgCardAlt()      { return Gdiplus::Color(255, 28, 41, 66); }   // #1C2942
inline Gdiplus::Color BgInput()        { return Gdiplus::Color(255, 13, 21, 38); }   // #0D1526
inline Gdiplus::Color BgTableRowAlt()  { return Gdiplus::Color(255, 18, 27, 45); }   // #121B2D

inline Gdiplus::Color BorderSubtle()   { return Gdiplus::Color(255, 39, 53, 77); }   // #27354D
inline Gdiplus::Color BorderActive()   { return Gdiplus::Color(255, 56, 189, 248); } // #38BDF8

inline Gdiplus::Color AccentEmerald()      { return Gdiplus::Color(255, 16, 185, 129); } // #10B981
inline Gdiplus::Color AccentEmeraldHover() { return Gdiplus::Color(255, 5, 150, 105); }  // #059669
inline Gdiplus::Color AccentCyan()         { return Gdiplus::Color(255, 56, 189, 248); } // #38BDF8
inline Gdiplus::Color AccentCyanHover()    { return Gdiplus::Color(255, 14, 165, 233); } // #0EA5E9
inline Gdiplus::Color AccentAmber()        { return Gdiplus::Color(255, 245, 158, 11); } // #F59E0B
inline Gdiplus::Color AccentDanger()       { return Gdiplus::Color(255, 239, 68, 68); }  // #EF4444
inline Gdiplus::Color AccentDangerHover()  { return Gdiplus::Color(255, 220, 38, 38); }  // #DC2626

inline Gdiplus::Color TextPrimary()    { return Gdiplus::Color(255, 248, 250, 252); } // #F8FAFC
inline Gdiplus::Color TextSecondary()  { return Gdiplus::Color(255, 148, 163, 184); } // #94A3B8
inline Gdiplus::Color TextMuted()      { return Gdiplus::Color(255, 100, 116, 139); } // #64748B

inline constexpr COLORREF kInputBgRef   = RGB(13, 21, 38);
inline constexpr COLORREF kInputTextRef = RGB(248, 250, 252);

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
                     const Gdiplus::Color& borderColor = BorderSubtle()) {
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
