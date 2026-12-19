#include "../ui/ui_taskbar.cpp"

#include <stdio.h>
#include <string.h>

using namespace octans_ui;

static int checks;

#define CHECK(expression) do { \
    ++checks; \
    if (!(expression)) { \
        fprintf(stderr, "第 %d 项检查失败：%s（第 %d 行）\n", \
                checks, #expression, __LINE__); \
        return 1; \
    } \
} while (0)

static TaskbarBatteryView MakeView(octans_device_view_t *device) {
    return {nullptr, device, L"测试设备"};
}

int main() {
    octans_device_view_t mouse = {};
    octans_device_view_t headset = {};
    strcpy(mouse.id, "dev:373e:luna33evo");
    strcpy(headset.id, "misiom:3a95:3ee3:95eebfca");
    mouse.kind = OCTANS_DEV_MOUSE;
    headset.kind = OCTANS_DEV_HEADSET;

    TaskbarBatteryView group[3] = {MakeView(&mouse), MakeView(&headset), {}};
    const unsigned mouse_only = OCTANS_FOLLOW_MOUSE;
    const unsigned headset_only = octans_follow_flag(OCTANS_DEV_HEADSET);
    const unsigned both = mouse_only | headset_only;

    /* 鼠标在前时，仅双设备自动组交换为耳机在左。 */
    CHECK(CompactPairIsAutomatic(group, 2));
    CHECK(!CompactPairIsAutomatic(group, 1));
    CHECK(!CompactPairIsAutomatic(group, 3));
    CHECK(!CompactPairIsAutomatic(nullptr, 2));
    CHECK(CompactPairNeedsSwap(group, 2, both));
    CHECK(!CompactPairNeedsSwap(group, 2, mouse_only));
    CHECK(!CompactPairNeedsSwap(group, 2, headset_only));
    CHECK(!CompactPairNeedsSwap(nullptr, 2, both));

    /* 已是耳机在左时保持顺序，不重复交换。 */
    std::swap(group[0], group[1]);
    CHECK(!CompactPairNeedsSwap(group, 2, both));

    /* 类别或设备身份不匹配时不得改变调用方顺序。 */
    std::swap(group[0], group[1]);
    headset.kind = OCTANS_DEV_EARBUDS;
    CHECK(!CompactPairNeedsSwap(group, 2, both));
    headset.kind = OCTANS_DEV_HEADSET;
    group[0].device = nullptr;
    CHECK(!CompactPairNeedsSwap(group, 2, both));
    CHECK(!CompactPairIsAutomatic(group, 2));
    group[0].device = &mouse;

    /* 逐设备覆盖全局设置：只有两个有效锚点都为自动时才允许交换。 */
    auto &state = GetState();
    for (auto &entry : state.displays) entry = {};
    state.capsule_anchor = ANCHOR_CUSTOM;
    CHECK(DisplayFor(mouse.id).capsule_anchor != ANCHOR_AUTO);
    CHECK(!CompactPairIsAutomatic(group, 2));
    DeviceDisplay &entry = state.displays[0];
    strcpy(entry.id, mouse.id);
    entry.mask = DISP_POSITION;
    entry.prefs.capsule_anchor = ANCHOR_AUTO;
    CHECK(DisplayFor(mouse.id).capsule_anchor == ANCHOR_AUTO);
    CHECK(DisplayFor(headset.id).capsule_anchor != ANCHOR_AUTO);
    CHECK(!CompactPairIsAutomatic(group, 2));
    entry.id[0] = '\0';
    entry.mask = 0;
    state.capsule_anchor = ANCHOR_AUTO;
    CHECK(CompactPairIsAutomatic(group, 2));

    /* 自动间距沿用 4 DIP，在 120% 缩放下为 5 个物理像素。 */
    CHECK(kAutoCapsuleGapDip == 4);
    CHECK(MulDiv(kAutoCapsuleGapDip, 96, 96) == 4);
    CHECK(MulDiv(kAutoCapsuleGapDip, 120, 96) == 5);
    CHECK(MulDiv(kAutoCapsuleGapDip, 144, 96) == 6);
    CHECK(MulDiv(kAutoCapsuleGapDip, 192, 96) == 8);

    printf("任务栏排列检查通过，共 %d 项\n", checks);
    return 0;
}
