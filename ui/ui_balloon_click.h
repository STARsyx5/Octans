#ifndef OCTANS_UI_BALLOON_CLICK_H
#define OCTANS_UI_BALLOON_CLICK_H

#include <stddef.h>
#include <stdint.h>

namespace octans_ui {

/* 点击发生时冻结的身份；后续隐藏、超时或新通知都不能改写它。 */
struct TrayDeferredBalloonClick {
    uint32_t tray_uid = 0;
    uint64_t request_id = 0;
    char device_id[64] = {};
};

/* 固定容量队列：Shell 可在一次同步调用中重入点击回调，不能依赖堆分配。 */
class TrayBalloonClickQueue {
public:
    static constexpr size_t kCapacity = 8;

    bool Push(const TrayDeferredBalloonClick &click) {
        for (size_t i = 0; i < count_; ++i) {
            if (SameClick(items_[i], click)) return true;
        }
        if (count_ == kCapacity) return false;
        items_[count_++] = click;
        return true;
    }

    bool Pop(TrayDeferredBalloonClick *out) {
        if (!out || count_ == 0) return false;
        *out = items_[0];
        --count_;
        for (size_t i = 0; i < count_; ++i) items_[i] = items_[i + 1];
        items_[count_] = {};
        return true;
    }

    void Clear() {
        count_ = 0;
        for (size_t i = 0; i < kCapacity; ++i) items_[i] = {};
    }

    size_t size() const { return count_; }

private:
    static bool SameClick(const TrayDeferredBalloonClick &a, const TrayDeferredBalloonClick &b) {
        if (a.tray_uid != b.tray_uid || a.request_id != b.request_id) return false;
        for (size_t i = 0; i < sizeof(a.device_id); ++i) {
            if (a.device_id[i] != b.device_id[i]) return false;
        }
        return true;
    }

    TrayDeferredBalloonClick items_[kCapacity] = {};
    size_t count_ = 0;
};

} /* namespace octans_ui */

#endif /* OCTANS_UI_BALLOON_CLICK_H */
