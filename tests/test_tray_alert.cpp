#include <windows.h>
#include <shellapi.h>
#undef PostMessageW

extern "C" BOOL WINAPI ProbeShellNotifyIcon(DWORD message, PNOTIFYICONDATAW data);
extern "C" UINT_PTR WINAPI ProbeSetTimer(HWND window, UINT_PTR id, UINT elapsed, TIMERPROC proc);
extern "C" BOOL WINAPI ProbeKillTimer(HWND window, UINT_PTR id);
extern "C" HICON WINAPI ProbeLoadIconW(HINSTANCE instance, LPCWSTR name);
extern "C" BOOL WINAPI ProbePostMessageW(HWND window, UINT message, WPARAM wp, LPARAM lp);

#define Shell_NotifyIconW ProbeShellNotifyIcon
#define SetTimer ProbeSetTimer
#define KillTimer ProbeKillTimer
#define LoadIconW ProbeLoadIconW
#define PostMessageW ProbePostMessageW
#include "../ui/ui_tray.cpp"
#undef Shell_NotifyIconW
#undef SetTimer
#undef KillTimer
#undef LoadIconW
#undef PostMessageW

#include <stdio.h>
#include <string.h>

using namespace octans_ui;

static int g_checks = 0;
#define CHECK(expr) do { \
    ++g_checks; \
    if (!(expr)) { \
        fprintf(stderr, "第 %d 项检查失败：%s（第 %d 行）\n", g_checks, #expr, __LINE__); \
        return 1; \
    } \
} while (0)

struct ShellCall {
    DWORD message = 0;
    UINT uid = 0;
    UINT callback = 0;
    wchar_t body[256] = {};
};

static constexpr size_t kMaxShellCalls = 64;
static ShellCall g_shell_calls[kMaxShellCalls];
static size_t g_shell_call_count = 0;
static bool g_icon_alive[0x10000] = {};
static UINT g_posted_message = 0;
static UINT g_sync_event = 0;

struct TimerState {
    UINT_PTR id = 0;
    UINT elapsed = 0;
    TIMERPROC proc = nullptr;
};
static TimerState g_timer;

struct AlertProbe {
    TrayNotificationBatch batch = {};
    uint64_t request = 0;
    AlertDelivery delivery = {};
    unsigned attempts = 0;
    unsigned commits = 0;
    unsigned retry_checks = 0;
    bool allow_retry = true;
};
static AlertProbe g_probe;

static void ProbeAttempt(const TrayNotificationBatch &batch, uint64_t request) {
    g_probe.batch = batch;
    g_probe.request = request;
    g_probe.delivery.Submit(request, 1000);
    ++g_probe.attempts;
}

static void ProbeCommit(const TrayNotificationBatch &batch, uint64_t request, void *) {
    if (batch.count == 1 && g_probe.delivery.request == request) {
        g_probe.delivery.Displayed(request);
        ++g_probe.commits;
    }
}

static bool ProbeRetryAllowed(const TrayNotificationBatch &batch, uint64_t request) {
    ++g_probe.retry_checks;
    return g_probe.allow_retry && batch.count == 1 && g_probe.delivery.request == request &&
           g_probe.delivery.attempts < 3u;
}

static void ResetProbe() {
    TrayCancelPendingBalloon();
    memset(g_shell_calls, 0, sizeof(g_shell_calls));
    memset(g_icon_alive, 0, sizeof(g_icon_alive));
    g_shell_call_count = 0;
    g_posted_message = 0;
    g_timer = {};
    g_probe = {};
    ResetDeferredBalloonClicks();
    g_tray.host_hwnd = reinterpret_cast<HWND>(static_cast<uintptr_t>(0x40000000));
    g_next_alert_uid = kAlertUidBase;
    g_requesting_balloon = false;
    g_sync_event = 0;
}

static size_t CountShellCalls(DWORD message) {
    size_t count = 0;
    for (size_t i = 0; i < g_shell_call_count; ++i)
        if (g_shell_calls[i].message == message) ++count;
    return count;
}

static UINT LastShellUid(DWORD message) {
    for (size_t i = g_shell_call_count; i > 0; --i)
        if (g_shell_calls[i - 1].message == message) return g_shell_calls[i - 1].uid;
    return 0;
}

static void MakeBatch(TrayNotificationBatch &batch, const char *device) {
    memset(&batch, 0, sizeof(batch));
    snprintf(batch.ids[0], sizeof(batch.ids[0]), "%s", device);
    batch.count = 1;
}

extern "C" BOOL WINAPI ProbeShellNotifyIcon(DWORD message, PNOTIFYICONDATAW data) {
    if (g_shell_call_count < kMaxShellCalls) {
        ShellCall &call = g_shell_calls[g_shell_call_count++];
        call.message = message;
        call.uid = data->uID;
        call.callback = data->uCallbackMessage;
        wcsncpy(call.body, data->szInfo, 255);
        call.body[255] = L'\0';
    }
    if (message == NIM_ADD) {
        g_icon_alive[data->uID] = TRUE;
        return TRUE;
    }
    if (message == NIM_MODIFY) {
        if (!g_icon_alive[data->uID]) return FALSE;
        if (g_sync_event) TrayOnBalloonEvent(data->uID, g_sync_event);
        return TRUE;
    }
    if (message == NIM_DELETE) {
        g_icon_alive[data->uID] = FALSE;
        return TRUE;
    }
    return FALSE;
}

extern "C" UINT_PTR WINAPI ProbeSetTimer(HWND window, UINT_PTR id, UINT elapsed, TIMERPROC proc) {
    if (window != g_tray.host_hwnd) return 0;
    g_timer.id = id;
    g_timer.elapsed = elapsed;
    g_timer.proc = proc;
    return id;
}

extern "C" BOOL WINAPI ProbeKillTimer(HWND window, UINT_PTR id) {
    if (window != g_tray.host_hwnd || g_timer.id != id) return FALSE;
    g_timer = {};
    return TRUE;
}

extern "C" HICON WINAPI ProbeLoadIconW(HINSTANCE, LPCWSTR) {
    return reinterpret_cast<HICON>(static_cast<uintptr_t>(1));
}

extern "C" BOOL WINAPI ProbePostMessageW(HWND window, UINT message, WPARAM, LPARAM) {
    if (window != g_tray.host_hwnd) return FALSE;
    g_posted_message = message;
    return TRUE;
}

int main() {
    TrayNotificationBatch batch = {};
    MakeBatch(batch, "设备-A");

    /* 隐藏重试必须为每次 Shell 请求分配独立 UID，并把三次尝试写入设备预算。 */
    ResetProbe();
    CHECK(TrayShowWarningBalloon(batch, L"低电量", L"设备-A 5%", ProbeAttempt,
                                 ProbeCommit, ProbeRetryAllowed, 51));
    const UINT first_uid = LastShellUid(NIM_ADD);
    CHECK(first_uid == kAlertUidBase + 1u);
    CHECK(g_probe.attempts == 1u && g_probe.delivery.attempts == 1u);
    CHECK(g_probe.commits == 0u);
    CHECK(g_shell_calls[0].callback == WM_APP_ALERT_CALLBACK);
    CHECK(g_timer.elapsed == 60000u);
    CHECK(TrayGetPendingBalloonClick(first_uid, nullptr) == false);

    TrayOnBalloonEvent(first_uid, NIN_BALLOONHIDE);
    CHECK(TrayHasPendingBalloon());
    CHECK(g_timer.elapsed == 30000u);
    CHECK(g_probe.commits == 0u);
    NotificationRetryProc(g_tray.host_hwnd, WM_TIMER, g_timer.id, 0);
    const UINT second_uid = LastShellUid(NIM_ADD);
    CHECK(second_uid == first_uid + 1u);
    CHECK(g_probe.attempts == 2u && g_probe.delivery.attempts == 2u);
    CHECK(g_probe.retry_checks == 1u);
    CHECK(!g_icon_alive[first_uid] && g_icon_alive[second_uid]);
    CHECK(g_timer.elapsed == 60000u);

    TrayOnBalloonEvent(second_uid, NIN_BALLOONHIDE);
    NotificationRetryProc(g_tray.host_hwnd, WM_TIMER, g_timer.id, 0);
    const UINT third_uid = LastShellUid(NIM_ADD);
    CHECK(third_uid == second_uid + 1u);
    CHECK(g_probe.attempts == 3u && g_probe.delivery.attempts == 3u);
    CHECK(CountShellCalls(NIM_ADD) == 3u);
    CHECK(CountShellCalls(NIM_MODIFY) == 3u);
    CHECK(CountShellCalls(NIM_DELETE) == 2u);

    TrayOnBalloonEvent(second_uid, NIN_BALLOONHIDE);
    CHECK(TrayHasPendingBalloon());
    CHECK(g_timer.elapsed == 60000u);
    TrayOnBalloonEvent(third_uid, NIN_BALLOONHIDE);
    CHECK(!TrayHasPendingBalloon());
    CHECK(g_timer.elapsed == 0u);
    CHECK(CountShellCalls(NIM_DELETE) == 3u);
    NotificationRetryProc(g_tray.host_hwnd, WM_TIMER, 0, 0);
    CHECK(g_probe.attempts == 3u);

    /* 充电、恢复或关闭告警后，重试门控必须取消旧批次，不能再次请求。 */
    ResetProbe();
    g_probe.allow_retry = false;
    CHECK(TrayShowWarningBalloon(batch, L"低电量", L"设备-A 5%", ProbeAttempt,
                                 ProbeCommit, ProbeRetryAllowed, 52));
    const UINT canceled_uid = LastShellUid(NIM_ADD);
    TrayOnBalloonEvent(canceled_uid, NIN_BALLOONHIDE);
    NotificationRetryProc(g_tray.host_hwnd, WM_TIMER, g_timer.id, 0);
    CHECK(g_probe.retry_checks == 1u);
    CHECK(g_probe.attempts == 1u);
    CHECK(CountShellCalls(NIM_ADD) == 1u);
    CHECK(!TrayHasPendingBalloon());
    CHECK(!g_icon_alive[canceled_uid]);

    /* 旧 UID 的展示、隐藏和点击都不得提交、清除或锁定新请求。 */
    ResetProbe();
    CHECK(TrayShowWarningBalloon(batch, L"低电量", L"设备-A 5%", ProbeAttempt,
                                 ProbeCommit, ProbeRetryAllowed, 53));
    const UINT stale_uid = LastShellUid(NIM_ADD);
    TrayOnBalloonEvent(stale_uid, NIN_BALLOONHIDE);
    NotificationRetryProc(g_tray.host_hwnd, WM_TIMER, g_timer.id, 0);
    const UINT current_uid = LastShellUid(NIM_ADD);
    CHECK(current_uid != stale_uid);

    TrayOnBalloonEvent(stale_uid, NIN_BALLOONSHOW);
    TrayOnBalloonEvent(stale_uid, NIN_BALLOONUSERCLICK);
    TrayOnBalloonEvent(stale_uid, NIN_BALLOONTIMEOUT);
    CHECK(g_probe.commits == 0u);
    CHECK(TrayHasPendingBalloon());
    CHECK(g_pending_balloon.tray_uid == current_uid);
    CHECK(!g_pending_balloon.shown);
    TrayDeferredBalloonClick ignored = {};
    CHECK(!TrayGetPendingBalloonClick(stale_uid, &ignored));

    TrayOnBalloonEvent(current_uid, NIN_BALLOONSHOW);
    CHECK(g_probe.commits == 1u);
    CHECK(g_probe.delivery.alerted);
    CHECK(g_timer.elapsed == 60000u);
    TrayDeferredBalloonClick click = {};
    CHECK(TrayGetPendingBalloonClick(current_uid, &click));
    CHECK(click.tray_uid == current_uid);
    CHECK(click.request_id == g_pending_balloon.request_id);
    CHECK(strcmp(click.device_id, "设备-A") == 0);
    TrayOnBalloonEvent(stale_uid, NIN_BALLOONHIDE);
    CHECK(TrayHasPendingBalloon());
    TrayOnBalloonEvent(current_uid, NIN_BALLOONSHOW);
    CHECK(g_probe.commits == 1u);
    TrayFinishBalloonClick(click);
    CHECK(!TrayHasPendingBalloon());
    TrayOnBalloonEvent(current_uid, NIN_BALLOONSHOW);
    CHECK(g_probe.commits == 1u);

    /* 看门狗清除后，同一 UID 的迟到展示不得重新锁存。 */
    ResetProbe();
    CHECK(TrayShowWarningBalloon(batch, L"低电量", L"设备-A 5%", ProbeAttempt,
                                 ProbeCommit, ProbeRetryAllowed, 54));
    const UINT watchdog_uid = LastShellUid(NIM_ADD);
    TrayOnBalloonEvent(watchdog_uid, NIN_BALLOONSHOW);
    CHECK(g_probe.commits == 1u);
    CHECK(g_timer.elapsed == 60000u);
    NotificationWatchdogProc(g_tray.host_hwnd, WM_TIMER, g_timer.id, 0);
    CHECK(!TrayHasPendingBalloon());
    CHECK(!g_icon_alive[watchdog_uid]);
    TrayOnBalloonEvent(watchdog_uid, NIN_BALLOONSHOW);
    CHECK(g_probe.commits == 1u);

    /* Shell 可在 NIM_MODIFY 内同步隐藏或展示，返回后必须进入正确分支。 */
    ResetProbe();
    g_sync_event = NIN_BALLOONHIDE;
    CHECK(TrayShowWarningBalloon(batch, L"低电量", L"设备-A 5%", ProbeAttempt,
                                 ProbeCommit, ProbeRetryAllowed, 55));
    CHECK(g_probe.attempts == 1u && g_probe.commits == 0u);
    CHECK(TrayHasPendingBalloon());
    CHECK(g_timer.elapsed == 30000u);
    g_sync_event = 0;
    NotificationRetryProc(g_tray.host_hwnd, WM_TIMER, g_timer.id, 0);
    CHECK(g_probe.attempts == 2u);

    ResetProbe();
    g_sync_event = NIN_BALLOONSHOW;
    CHECK(TrayShowWarningBalloon(batch, L"低电量", L"设备-A 5%", ProbeAttempt,
                                 ProbeCommit, ProbeRetryAllowed, 56));
    CHECK(g_probe.attempts == 1u && g_probe.commits == 1u);
    CHECK(TrayHasPendingBalloon());
    CHECK(g_timer.elapsed == 60000u);
    g_sync_event = 0;

    /* 同步点击必须先冻结身份，再通过固定容量队列延迟处理。 */
    ResetProbe();
    g_sync_event = NIN_BALLOONUSERCLICK;
    CHECK(TrayShowWarningBalloon(batch, L"低电量", L"设备-A 5%", ProbeAttempt,
                                 ProbeCommit, ProbeRetryAllowed, 57));
    g_sync_event = 0;
    CHECK(g_probe.attempts == 1u && g_probe.commits == 1u);
    CHECK(TrayHasPendingBalloon());
    CHECK(!TrayIsBalloonRequestInProgress());
    CHECK(!TrayConsumeDeferredBalloonClick(&click));
    g_requesting_balloon = false;
    CHECK(TrayGetPendingBalloonClick(LastShellUid(NIM_ADD), &click));
    TrayDeferBalloonClick(click);
    CHECK(g_posted_message == WM_APP_DEFERRED_BALLOON_CLICK);
    CHECK(TrayConsumeDeferredBalloonClick(&click));
    CHECK(click.tray_uid == LastShellUid(NIM_ADD));
    CHECK(strcmp(click.device_id, "设备-A") == 0);
    CHECK(!TrayConsumeDeferredBalloonClick(&click));

    TrayCancelPendingBalloon();
    printf("通知请求边界检查通过，共 %d 项\n", g_checks);
    return 0;
}
