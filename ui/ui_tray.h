#ifndef OCTANS_UI_TRAY_H
#define OCTANS_UI_TRAY_H

#include "ui_internal.h"
#include "ui_balloon_click.h"

namespace octans_ui {

bool TrayInit(HWND host_hwnd);
void TrayShutdown();

/* Sync all tray icons (1 fallback icon if 0 pinned devices are active, or 1 dedicated icon per pinned device). */
void TraySyncAll(
    const octans_device_view_t *devices,
    size_t count,
    const char (*pinned_ids)[64],
    size_t pinned_count,
    TrayStyle style,
    float tray_scale
);

/* Re-add all active tray icons after Explorer restart ("TaskbarCreated"). */
void TrayHandleTaskbarCreated();

/* Query exact screen rectangle for a tray icon uID (falls back across cursor/first active slot). */
bool TrayGetIconRectForUid(UINT tray_uid, RECT *out_rc);

/* Query screen anchor point for a specific tray icon uID (0 = first active icon, falls back to cursor). */
POINT TrayGetAnchorPoint(UINT tray_uid = 0);

/* Resolve taskbar-visible anchor point (prefers unpinned Octans logo, else pinned icon on taskbar,
 * else overflow/chevron area when all icons are inside the overflow popup). */
bool TrayGetTaskbarAnchorPoint(POINT *out_pt);

/* Resolve which device index in UiState::devices corresponds to a clicked tray icon uID (-1 if fallback/none). */
int TrayFindDeviceIndexForUid(UINT tray_uid);

/* Drop cached Direct2D/DirectWrite factories when resident idle in tray (recreated lazily on next icon change). */
void TrayReleaseRenderCache();
// Tray icons and taskbar surfaces are drawn on the same UI thread.
HRESULT CreateTrayRenderTarget(const D2D1_RENDER_TARGET_PROPERTIES &props, ID2D1DCRenderTarget **out);

/* 一次通知实际涉及的设备；由通知状态机持有，重试不会读取外部可变批次。 */
struct TrayNotificationBatch {
    char ids[MAX_DEVICES][64] = {};
    size_t count = 0;
};

/* 每次 Shell 请求增加一次尝试；是否已展示由提交回调单独确认。 */
typedef void (*TrayBalloonAttemptFn)(const TrayNotificationBatch &batch, uint64_t request_id);
/* 气球展示后提交锁存；仅 Shell 接受请求时返回 true，调用方不得据此锁存。 */
typedef void (*TrayBalloonCommitFn)(const TrayNotificationBatch &batch, uint64_t request_id, void *userdata);
/* 在发出重试前重新核验；返回 false 时取消本次通知。 */
typedef bool (*TrayBalloonRetryAllowedFn)(const TrayNotificationBatch &batch, uint64_t request_id);
bool TrayShowWarningBalloon(const TrayNotificationBatch &batch, const wchar_t *title, const wchar_t *body,
                            TrayBalloonAttemptFn attempt, TrayBalloonCommitFn commit,
                            TrayBalloonRetryAllowedFn retry_allowed, uint64_t commit_request,
                            unsigned attempts = 1);
bool TrayHasPendingBalloon();
void TrayCancelPendingBalloon();
bool TrayGetPendingBalloonClick(UINT tray_uid, TrayDeferredBalloonClick *out);
bool TrayIsBalloonRequestInProgress();

/* 同步点击先冻结身份；随后的隐藏或新请求不得改写已排队点击的目标。 */
void TrayDeferBalloonClick(const TrayDeferredBalloonClick &click);
bool TrayConsumeDeferredBalloonClick(TrayDeferredBalloonClick *out);
void TrayFinishBalloonClick(const TrayDeferredBalloonClick &click);
/* 仅处理当前请求的回调；每次尝试使用独立 UID，过期回调不得命中后续请求。 */
void TrayOnBalloonEvent(UINT tray_uid, UINT event);

} /* namespace octans_ui */

#endif /* OCTANS_UI_TRAY_H */
