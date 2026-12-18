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

/* 通知专用隐藏载体的回调 ID，不属于任何可见设备槽位。 */
bool TrayIsNotificationUid(UINT tray_uid);

/* 一次通知实际涉及的设备；由通知状态机持有，重试不会读取外部可变批次。 */
struct TrayNotificationBatch {
    char ids[MAX_DEVICES][64] = {};
    size_t count = 0;
};

/* 气球展示后提交锁存；仅 Shell 接受请求时返回 true，调用方不得据此锁存。 */
typedef void (*TrayBalloonCommitFn)(const TrayNotificationBatch &batch, void *userdata);
bool TrayShowWarningBalloon(const TrayNotificationBatch &batch, const wchar_t *title, const wchar_t *body,
                            TrayBalloonCommitFn commit, void *userdata, unsigned attempts = 1);
bool TrayHasPendingBalloon();
void TrayCancelPendingBalloon();
bool TrayGetPendingBalloonClick(UINT tray_uid, TrayDeferredBalloonClick *out);
bool TrayIsBalloonRequestInProgress();

/* 同步点击先冻结身份；随后的隐藏或新请求不得改写已排队点击的目标。 */
void TrayDeferBalloonClick(const TrayDeferredBalloonClick &click);
bool TrayConsumeDeferredBalloonClick(TrayDeferredBalloonClick *out);
void TrayFinishBalloonClick(const TrayDeferredBalloonClick &click);
void TrayOnBalloonEvent(UINT tray_uid, UINT event);

} /* namespace octans_ui */

#endif /* OCTANS_UI_TRAY_H */
