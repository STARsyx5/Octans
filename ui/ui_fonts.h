#ifndef OCTANS_UI_FONTS_H
#define OCTANS_UI_FONTS_H

#include "ui_internal.h"

namespace octans_ui {

/* Load private Anthropic Serif Web + Noto Serif SC fonts into DirectWrite & GDI. */
bool FontsInit();
void FontsShutdown();
bool IsSystemFont(const wchar_t *family);
const wchar_t *DigitFamily(const FontPrefs &prefs);
void ApplyDigitFont(IDWriteTextLayout *layout, const wchar_t *text);
void DrawNumericLabel(IDWriteFactory *factory, ID2D1RenderTarget *target, const wchar_t *text,
                      IDWriteTextFormat *format, const D2D1_RECT_F &bounds, ID2D1Brush *brush);
void DrawBatteryText(IDWriteFactory *factory, ID2D1RenderTarget *ctx, const wchar_t *text,
                     IDWriteTextFormat *fmt, const D2D1_RECT_F &rect, ID2D1Brush *brush,
                     IDWriteTypography *typography = nullptr);

/* Create an IDWriteTextFormat using Anthropic Serif Web for Latin/Digits and
 * Noto Serif SC (思源宋体) for CJK via DirectWrite IDWriteFontFallback. */
bool CreateOctansTextFormat(
    IDWriteFactory *dwrite,
    DWRITE_FONT_WEIGHT weight,
    float font_size,
    DWRITE_TEXT_ALIGNMENT text_align,
    DWRITE_FONT_STRETCH stretch,
    bool add_ellipsis,
    ComPtr<IDWriteTextFormat> &out,
    const wchar_t *family = nullptr
);

bool CreateOctansDigitFormat(
    IDWriteFactory *dwrite,
    DWRITE_FONT_WEIGHT weight,
    float font_size,
    ComPtr<IDWriteTextFormat> &out
);

bool CreatePulsarDigitFormat(
    IDWriteFactory *dwrite,
    DWRITE_FONT_WEIGHT weight,
    float font_size,
    ComPtr<IDWriteTextFormat> &out
);

/* Apply low-gamma + contrast-enhanced DirectWrite rendering parameters so high-contrast
 * thin serif strokes (e.g. 'W', 'a') render evenly without hairline fade or clipping. */
void ApplyCrispTextRenderingParams(IDWriteFactory *dwrite, ID2D1RenderTarget *rt);

/* Primary GDI font family name for native child EDIT controls. */
const wchar_t *GetEditControlFontFamily();
/* Script-aware GDI font family matching DirectWrite primary/fallback for inline EDIT controls. */
const wchar_t *GetEditControlFontFamilyForText(const wchar_t *text);

} /* namespace octans_ui */

#endif /* OCTANS_UI_FONTS_H */
