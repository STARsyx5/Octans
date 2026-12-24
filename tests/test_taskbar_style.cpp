#include "../ui/ui_api.cpp"
#include "../ui/ui_tray.cpp"
#include <initializer_list>

using namespace octans_ui;

static int checks;
#define CHECK(condition) do { ++checks; if (!(condition)) { printf("任务栏检查失败：%d\n", __LINE__); return 1; } } while (0)

static int CheckNovaTray() {
    octans_device_view_t device = {};
    device.power_state = OCTANS_PWR_DISCHARGING;
    for (int side : {16, 20, 24, 32}) {
        for (auto kind : {OCTANS_DEV_MOUSE, OCTANS_DEV_HEADSET}) {
            device.kind = kind;
            for (int percent : {-1, 0, 9, 50, 100}) {
                device.battery_percent = percent;
                const bool dark = kind == OCTANS_DEV_HEADSET;
                HICON icon = RenderNotificationIcon(&device, TRAY_STYLE_STACK, .8f, side, dark, DIGIT_AUTO);
                ICONINFO info = {};
                CHECK(icon && GetIconInfo(icon, &info));
                BITMAPINFO bitmap = {};
                bitmap.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
                bitmap.bmiHeader.biWidth = side;
                bitmap.bmiHeader.biHeight = -side;
                bitmap.bmiHeader.biPlanes = 1;
                bitmap.bmiHeader.biBitCount = 32;
                RGBQUAD pixels[32 * 32] = {};
                HDC screen = GetDC(nullptr);
                const int rows = GetDIBits(screen, info.hbmColor, 0, side, pixels, &bitmap, DIB_RGB_COLORS);
                ReleaseDC(nullptr, screen);
                DeleteObject(info.hbmColor);
                DeleteObject(info.hbmMask);
                DestroyIcon(icon);
                CHECK(rows == side);
                int glyph = 0, digit_rows = 0, fill = 0;
                const int top = static_cast<int>(roundf(side * .41f));
                const int bottom = side - static_cast<int>(roundf(side * .08f));
                for (int row = 0; row < side; ++row) {
                    int visible = 0;
                    for (int column = 0; column < side; ++column) {
                        const auto &pixel = pixels[row * side + column];
                        if (pixel.rgbReserved > 100) ++visible;
                        if (row == side - 1 && pixel.rgbReserved > 120 && pixel.rgbGreen > 140) ++fill;
                    }
                    if (row < top) glyph += visible;
                    if (row > top && row < bottom - 1 && visible) ++digit_rows;
                    if (row == top || row == bottom - 1) CHECK(!visible);
                }
                CHECK(glyph >= side && digit_rows > 0);
                if (percent >= 0) CHECK(digit_rows >= bottom - top - 3);
                if (percent == 100) CHECK(fill >= side - 4);
                if (percent <= 0) CHECK(fill == 0);
            }
        }
    }
    return 0;
}

static int CheckStyles(const wchar_t *ini) {
    auto &state = GetState();
    state.tray_style = TRAY_STYLE_STACK;
    state.tray_scale = 3.f;
    state.digit_color = DIGIT_WHITE;
    SaveUiConfig();
    DeviceDisplay entry = {};
    strcpy(entry.id, "local");
    entry.mask = DISP_DIGIT_COLOR;
    entry.prefs.digit_color = DIGIT_BLACK;
    StoreDisplay(entry);
    strcpy(entry.id, "mixed");
    entry.mask |= DISP_GAP | DISP_SCREEN;
    entry.prefs.capsule_gap = -6;
    wcscpy(entry.prefs.taskbar_display, L"DISPLAY2");
    StoreDisplay(entry);
    CHECK(WritePrivateProfileStringW(L"DeviceDisplay", L"legacy", L"16,0,0,0,1,1,1,100,", ini));
    CHECK(WritePrivateProfileStringW(L"DeviceDisplay", L"gap", L"2048,0,0,0,1,0,1,100,0,0,0,-3,", ini));
    CHECK(WritePrivateProfileStringW(L"DeviceStyles", L"custom", L"4", ini));
    CHECK(WritePrivateProfileStringW(L"DeviceScales", L"custom", L"300", ini));
    state.tray_style = TRAY_STYLE_OCTANS;
    state.tray_scale = .5f;
    state.digit_color = DIGIT_AUTO;
    LoadUiConfig();
    CHECK(state.tray_style == TRAY_STYLE_STACK && state.tray_scale == 3.f);
    CHECK(DisplayFor("legacy").capsule_bold && DisplayFor("legacy").digit_color == DIGIT_WHITE);
    CHECK(DisplayFor("gap").capsule_gap == -3 && DisplayFor("gap").digit_color == DIGIT_WHITE);
    CHECK(DisplayFor("local").digit_color == DIGIT_BLACK);
    CHECK(DisplayFor("mixed").digit_color == DIGIT_BLACK && DisplayFor("mixed").capsule_gap == -6);
    CHECK(!wcscmp(DisplayFor("mixed").taskbar_display, L"DISPLAY2"));
    state.tray_style = TRAY_STYLE_NEBULA;
    state.tray_scale = .5f;
    CHECK(GetEffectiveDeviceStyle(state, "custom") == TRAY_STYLE_STACK);
    CHECK(GetEffectiveDeviceScale(state, "custom") == 3.f);
    CHECK(ParseDigitColor(999) == DIGIT_AUTO);

    const auto original = HexColor(0x456789);
    CHECK(DigitInk(DIGIT_AUTO, original).r == original.r);
    CHECK(DigitInk(DisplayFor("local").digit_color, original).r == 0);
    CHECK(DigitInk(DisplayFor("custom").digit_color, original).r == 1);

    auto &device = state.devices[0];
    strcpy(device.id, "custom");
    state.device_count = 1;
    constexpr int side = 42;
    for (auto kind : {OCTANS_DEV_MOUSE, OCTANS_DEV_KEYBOARD, OCTANS_DEV_HEADSET, OCTANS_DEV_GAMEPAD}) {
        device.kind = kind;
        for (int percent : {-1, 0, 50, 100, 101}) {
            state.digit_color = percent == 50 ? DIGIT_BLACK : DIGIT_WHITE;
            device.power_state = percent == 101 ? OCTANS_PWR_OFFLINE : OCTANS_PWR_DISCHARGING;
            device.battery_percent = percent == 101 ? 100 : percent;
            CapsuleInk ink = {};
            HICON icon = RenderCapsuleIcon(device.id, side, true, ink);
            CHECK(icon && ink.left >= 0 && ink.right <= side && ink.left < ink.right);
            ICONINFO info = {};
            CHECK(GetIconInfo(icon, &info));
            BITMAPINFO bitmap = {};
            bitmap.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            bitmap.bmiHeader.biWidth = side;
            bitmap.bmiHeader.biHeight = -side;
            bitmap.bmiHeader.biPlanes = 1;
            bitmap.bmiHeader.biBitCount = 32;
            RGBQUAD pixels[side][side] = {};
            HDC dc = GetDC(nullptr);
            const int rows = GetDIBits(dc, info.hbmColor, 0, side, pixels, &bitmap, DIB_RGB_COLORS);
            ReleaseDC(nullptr, dc);
            DeleteObject(info.hbmMask);
            DeleteObject(info.hbmColor);
            DestroyIcon(icon);
            CHECK(rows == side);
            int glyph = 0, digits = 0, bar = 0, spacing = 0;
            for (int row = 0; row < side; ++row) {
                for (const auto &pixel : pixels[row]) {
                    if (row < 16 && pixel.rgbReserved > 100) ++glyph;
                    if (row >= 18 && row < 36 && pixel.rgbReserved > 110) {
                        const bool dark = pixel.rgbGreen == 0 && pixel.rgbRed == 0 && pixel.rgbBlue == 0;
                        if (dark == (state.digit_color == DIGIT_BLACK)) ++digits;
                    }
                    if ((row == 18 || row == 35) && pixel.rgbReserved > 64) ++spacing;
                    if (row == 39 && pixel.rgbGreen > 140) ++bar;
                }
            }
            CHECK(glyph > 10 && digits > 5);
            CHECK(spacing == 0);
            const int expected = percent == 100 ? 30 : percent == 50 ? 15 : 0;
            CHECK(abs(bar - expected) <= 1);
        }
    }
    CHECK(CheckNovaTray() == 0);
    printf("任务栏样式：%d 项检查通过\n", checks);
    return 0;
}

int main() {
    wchar_t current[MAX_PATH] = {}, root[MAX_PATH] = {};
    const DWORD length = GetCurrentDirectoryW(MAX_PATH, current);
    CHECK(length && length < MAX_PATH - 64);
    _snwprintf(root, MAX_PATH - 1, L"%ls\\build\\Octans-UI-%lu-%llu", current, GetCurrentProcessId(), GetTickCount64());
    CHECK(CreateDirectoryW(root, nullptr));
    CHECK(SetEnvironmentVariableW(L"APPDATA", root));
    wchar_t dir[MAX_PATH] = {}, ini[MAX_PATH] = {};
    GetUiIniPath(dir, ini);
    CHECK(dir[0] && !wcsncmp(dir, root, wcslen(root)));
    const int result = CheckStyles(ini);
    DeleteFileW(ini);
    RemoveDirectoryW(dir);
    RemoveDirectoryW(root);
    return result;
}
