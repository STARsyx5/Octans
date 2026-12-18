#include "../ui/ui_fonts.h"
#include <stdio.h>

namespace octans_ui {
UiState &GetState() {
    static UiState state;
    return state;
}
}

using namespace octans_ui;

static int checks;
#define CHECK(condition) do { ++checks; if (!(condition)) { printf("字体检查失败，行号 %d\n", __LINE__); return 1; } } while (0)

int main() {
    ComPtr<IDWriteFactory> factory;
    CHECK(SUCCEEDED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
        reinterpret_cast<IUnknown **>(factory.Put()))));
    auto &prefs = GetState().fonts;
    CHECK(!prefs.family[0] && !prefs.mono_digits);
    CHECK(!IsSystemFont(L"Octans_Missing_Font_12345"));
    CHECK(IsSystemFont(L"Segoe UI"));
    wcscpy(prefs.family, L"Segoe UI");
    ComPtr<IDWriteTextFormat> format;
    wchar_t name[128] = {};
    CHECK(CreateOctansDigitFormat(factory.Get(), DWRITE_FONT_WEIGHT_REGULAR, 12.f, format));
    CHECK(SUCCEEDED(format->GetFontFamilyName(name, ARRAYSIZE(name))));
    CHECK(!wcscmp(name, prefs.family));
    prefs.mono_digits = true;
    CHECK(IsSystemFont(DigitFamily(prefs)));
    CHECK(CreateOctansTextFormat(factory.Get(), DWRITE_FONT_WEIGHT_REGULAR, 14.f,
        DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_FONT_STRETCH_NORMAL, false, format));
    const wchar_t label[] = L"间隔 300 秒";
    ComPtr<IDWriteTextLayout> mixed;
    CHECK(SUCCEEDED(factory->CreateTextLayout(label, ARRAYSIZE(label) - 1, format.Get(), 200, 40, mixed.Put())));
    ApplyDigitFont(mixed.Get(), label);
    for (UINT32 index = 0; index < ARRAYSIZE(label) - 1; ++index) {
        CHECK(SUCCEEDED(mixed->GetFontFamilyName(index, name, ARRAYSIZE(name))));
        CHECK(!wcscmp(name, index >= 3 && index <= 5 ? DigitFamily(prefs) : prefs.family));
    }
    for (int tray = 0; tray <= 1; ++tray) {
        auto create = tray ? CreatePulsarDigitFormat : CreateOctansDigitFormat;
        CHECK(create(factory.Get(), DWRITE_FONT_WEIGHT_BOLD, 19.5f, format));
        CHECK(SUCCEEDED(format->GetFontFamilyName(name, ARRAYSIZE(name))));
        CHECK(!wcscmp(name, DigitFamily(prefs)));
        float width = 0;
        for (wchar_t digit = L'0'; digit <= L'9'; ++digit) {
            ComPtr<IDWriteTextLayout> layout;
            DWRITE_TEXT_METRICS metrics = {};
            CHECK(SUCCEEDED(factory->CreateTextLayout(&digit, 1, format.Get(), 100, 40, layout.Put())));
            CHECK(SUCCEEDED(layout->GetMetrics(&metrics)));
            if (digit == L'0') width = metrics.width;
            CHECK(width > 0 && fabsf(metrics.width - width) < .001f);
        }
    }
    FontsShutdown();
    printf("字体检查通过，共 %d 项\n", checks);
    return 0;
}
