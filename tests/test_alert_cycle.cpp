#include "../ui/ui_tray.h"
#include "../ui/ui_tray.cpp"

namespace octans_ui {
/* 只记录通知请求，不调用真实 Shell；尝试与展示仍由生产状态机回调处理。 */
bool ProbeTrayShowWarningBalloon(const TrayNotificationBatch &batch, const wchar_t *title,
                                 const wchar_t *body, TrayBalloonAttemptFn attempt,
                                 TrayBalloonCommitFn commit, TrayBalloonRetryAllowedFn retry_allowed,
                                 uint64_t commit_request, unsigned attempts = 1);
}

#define TrayShowWarningBalloon ProbeTrayShowWarningBalloon
#include "../ui/ui_api.cpp"
#undef TrayShowWarningBalloon

#include <stdio.h>

using namespace octans_ui;

static int g_checks = 0;
#define CHECK(expr) do { \
    ++g_checks; \
    if (!(expr)) { \
        fprintf(stderr, "第 %d 项检查失败：%s（第 %d 行）\n", g_checks, #expr, __LINE__); \
        return 1; \
    } \
} while (0)

struct AlertRequest {
    TrayNotificationBatch batch = {};
    TrayBalloonAttemptFn attempt = nullptr;
    TrayBalloonCommitFn commit = nullptr;
    TrayBalloonRetryAllowedFn retry_allowed = nullptr;
    uint64_t id = 0;
};
static AlertRequest g_requests[8];
static size_t g_request_count = 0;

namespace octans_ui {
bool ProbeTrayShowWarningBalloon(const TrayNotificationBatch &batch, const wchar_t *,
                                 const wchar_t *, TrayBalloonAttemptFn attempt,
                                 TrayBalloonCommitFn commit, TrayBalloonRetryAllowedFn retry_allowed,
                                 uint64_t commit_request, unsigned) {
    if (g_request_count >= 8) return false;
    AlertRequest &request = g_requests[g_request_count++];
    request.batch = batch;
    request.attempt = attempt;
    request.commit = commit;
    request.retry_allowed = retry_allowed;
    request.id = commit_request;
    return true;
}
}

static void ResetAlertCycle() {
    GetState() = {};
    alert_request_id = 0;
    g_request_count = 0;
    memset(g_requests, 0, sizeof(g_requests));
    UiState &st = GetState();
    st.device_count = 1;
    octans_device_view_t &device = st.devices[0];
    strcpy(device.id, "设备-A");
    device.power_state = OCTANS_PWR_DISCHARGING;
    device.battery_percent = 5;
    st.alert_config_count = 1;
    strcpy(st.alert_configs[0].id, device.id);
    st.alert_configs[0].enabled = 1;
    st.alert_configs[0].threshold = 10;
}

static UiState::DeviceAlertLatch *FindProbeLatch() {
    return FindOrCreateAlertLatch(GetState().devices[0].id);
}

int main() {
    /* 触发后升到 12%，仍低于 15% 恢复线；迟到展示必须锁存同一周期。 */
    ResetAlertCycle();
    EvaluateLowBatteryAlerts();
    CHECK(g_request_count == 1);
    const AlertRequest &first = g_requests[0];
    CHECK(first.batch.count == 1);
    CHECK(strcmp(first.batch.ids[0], "设备-A") == 0);
    CHECK(first.attempt && first.commit && first.retry_allowed);
    first.attempt(first.batch, first.id);
    auto *latch = FindProbeLatch();
    CHECK(latch && latch->delivery.attempts == 1u);

    GetState().devices[0].battery_percent = 12;
    CHECK(DeviceAlertCycleActive(GetState().devices[0].id));
    CHECK(first.retry_allowed(first.batch, first.id));
    first.commit(first.batch, first.id, nullptr);
    CHECK(latch->delivery.alerted);

    /* 回落到触发阈值后不得再次通知；超过恢复线才重置预算。 */
    GetState().devices[0].battery_percent = 10;
    EvaluateLowBatteryAlerts();
    CHECK(g_request_count == 1);
    GetState().devices[0].battery_percent = 14;
    CHECK(DeviceAlertCycleActive(GetState().devices[0].id));
    EvaluateLowBatteryAlerts();
    CHECK(g_request_count == 1);
    GetState().devices[0].battery_percent = 15;
    CHECK(!DeviceAlertCycleActive(GetState().devices[0].id));
    CHECK(!first.retry_allowed(first.batch, first.id));
    EvaluateLowBatteryAlerts();
    CHECK(latch->delivery.attempts == 0u);
    CHECK(!latch->delivery.alerted);

    /* 新周期可以重新提醒；充电、满电、禁用和未知电量都不是活动周期。 */
    GetState().devices[0].battery_percent = 5;
    EvaluateLowBatteryAlerts();
    CHECK(g_request_count == 2);
    const AlertRequest &second = g_requests[1];
    second.attempt(second.batch, second.id);
    CHECK(latch->delivery.attempts == 1u && !latch->delivery.alerted);
    GetState().devices[0].power_state = OCTANS_PWR_CHARGING;
    CHECK(!DeviceAlertCycleActive(GetState().devices[0].id));
    CHECK(!second.retry_allowed(second.batch, second.id));
    GetState().devices[0].power_state = OCTANS_PWR_FULL;
    CHECK(!DeviceAlertCycleActive(GetState().devices[0].id));
    GetState().devices[0].power_state = OCTANS_PWR_DISCHARGING;
    GetState().devices[0].battery_percent = -1;
    CHECK(!DeviceAlertCycleActive(GetState().devices[0].id));
    GetState().devices[0].battery_percent = 5;
    GetState().alert_configs[0].enabled = 0;
    CHECK(!DeviceAlertCycleActive(GetState().devices[0].id));
    EvaluateLowBatteryAlerts();
    CHECK(latch->delivery.attempts == 0u && !latch->delivery.alerted);

    ResetAlertCycle();
    printf("低电量周期检查通过，共 %d 项\n", g_checks);
    return 0;
}
