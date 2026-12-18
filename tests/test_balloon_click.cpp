#include "../ui/ui_balloon_click.h"

#include <stdio.h>
#include <string.h>

using octans_ui::TrayBalloonClickQueue;
using octans_ui::TrayDeferredBalloonClick;

static int g_checks = 0;

#define CHECK(expr) do { \
    ++g_checks; \
    if (!(expr)) { \
        fprintf(stderr, "第 %d 项检查失败：%s（第 %d 行）\n", g_checks, #expr, __LINE__); \
        return 1; \
    } \
} while (0)

static TrayDeferredBalloonClick MakeClick(uint32_t uid, uint64_t request, const char *device) {
    TrayDeferredBalloonClick click = {};
    click.tray_uid = uid;
    click.request_id = request;
    snprintf(click.device_id, sizeof(click.device_id), "%s", device ? device : "");
    return click;
}

int main() {
    TrayBalloonClickQueue queue;
    TrayDeferredBalloonClick out = {};

    /* 同步 USERCLICK 后同步 HIDE/TIMEOUT：清空待展示状态不应影响冻结快照。 */
    const TrayDeferredBalloonClick hidden = MakeClick(1, 41, "告警设备-A");
    CHECK(queue.Push(hidden));
    CHECK(queue.size() == 1);
    CHECK(queue.Pop(&out));
    CHECK(out.tray_uid == 1);
    CHECK(out.request_id == 41);
    CHECK(strcmp(out.device_id, "告警设备-A") == 0);
    CHECK(queue.size() == 0);
    CHECK(!queue.Pop(&out));

    /* 同一通知的重复同步点击合并，打开一次面板，不留下第二次待处理消息。 */
    CHECK(queue.Push(hidden));
    CHECK(queue.Push(hidden));
    CHECK(queue.size() == 1);
    CHECK(queue.Pop(&out));
    CHECK(queue.size() == 0);

    /* 不同载体或不同请求必须保留各自身份；旧点击不能误删新通知的点击。 */
    const TrayDeferredBalloonClick new_hidden = MakeClick(1, 42, "告警设备-B");
    const TrayDeferredBalloonClick visible = MakeClick(10, 43, "告警设备-C");
    CHECK(queue.Push(hidden));
    CHECK(queue.Push(new_hidden));
    CHECK(queue.Push(visible));
    CHECK(queue.size() == 3);
    CHECK(queue.Pop(&out));
    CHECK(out.request_id == 41 && strcmp(out.device_id, "告警设备-A") == 0);
    CHECK(queue.Pop(&out));
    CHECK(out.request_id == 42 && strcmp(out.device_id, "告警设备-B") == 0);
    CHECK(queue.Pop(&out));
    CHECK(out.tray_uid == 10 && out.request_id == 43 && strcmp(out.device_id, "告警设备-C") == 0);

    /* 快照满时拒绝新项，不覆盖先到的点击；清空后可以继续复用。 */
    for (size_t i = 0; i < TrayBalloonClickQueue::kCapacity; ++i) {
        CHECK(queue.Push(MakeClick(10, 100 + i, "设备-已排队")));
    }
    CHECK(!queue.Push(MakeClick(1, 200, "设备-溢出")));
    CHECK(queue.size() == TrayBalloonClickQueue::kCapacity);
    CHECK(queue.Pop(&out));
    CHECK(out.request_id == 100);
    queue.Clear();
    CHECK(queue.size() == 0);
    CHECK(!queue.Pop(&out));
    CHECK(queue.Push(MakeClick(1, 300, "设备-清空后")));
    CHECK(queue.Pop(&out));
    CHECK(out.request_id == 300 && strcmp(out.device_id, "设备-清空后") == 0);

    CHECK(!queue.Pop(nullptr));
    printf("通知点击身份检查通过，共 %d 项\n", g_checks);
    return 0;
}
