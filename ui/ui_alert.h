#ifndef OCTANS_UI_ALERT_H
#define OCTANS_UI_ALERT_H

#include <stdint.h>

namespace octans_ui {

/* 仅根据现有快照评估；静默时段、Shell 拒绝和回调缺失共用同一低电量周期的预算。 */
struct AlertDelivery {
    uint64_t retry_after;
    uint32_t request;
    uint8_t attempts;
    bool alerted;

    bool Ready(uint64_t now) const {
        return !alerted && attempts < 3 && now >= retry_after;
    }
    void Submit(uint32_t uid, uint64_t now) {
        request = uid;
        ++attempts;
        retry_after = now + 60000u;
    }
    void Displayed(uint32_t uid) {
        if (uid && uid == request) alerted = true;
    }
};

} /* namespace octans_ui */
#endif
