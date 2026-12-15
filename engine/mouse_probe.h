#ifndef OCTANS_MOUSE_PROBE_H
#define OCTANS_MOUSE_PROBE_H

#include <stddef.h>
#include <stdint.h>

#include <string.h>

#include "../core/hid_enum.h"
#include "octans_input.h"
#include "frame.h"

static inline uint32_t octans_mouse_listen_remaining(uint64_t now, uint64_t last_input, uint64_t deadline) {
    if (now >= deadline || now < last_input || now - last_input >= OCTANS_MOUSE_IDLE_MS) return 0;
    uint64_t active_ms = OCTANS_MOUSE_IDLE_MS - (now - last_input);
    return (uint32_t)(deadline - now < active_ms ? deadline - now : active_ms);
}

static inline int octans_mouse_has_result(const octans_proto_reading_t *readings, size_t count,
                                          const char *group) {
    for (size_t index = 0; index < count; ++index) {
        const octans_proto_reading_t *reading = &readings[index];
        if (reading->kind == OCTANS_DEV_MOUSE && !strcmp(reading->input_group, group) &&
            (reading->valid || reading->asleep || reading->offline || reading->link_online)) return 1;
    }
    return 0;
}

/* 首选鼠标协议失败时只标记接口，不能提前占用整个接收器分组；
 * 自动用户规则和标准 HID 回退仍然需要访问同组其他集合。 */
static inline void octans_mouse_probe_mark_failed(const octans_hid_info_t *ifaces,
                                                  size_t iface_count, size_t pos,
                                                  uint8_t *failed) {
    for (size_t other = 0; other < iface_count; ++other)
        if (!strcmp(ifaces[pos].group_key, ifaces[other].group_key)) failed[other] = 1;
}

/* 只有真实读数或可用缓存才能占用分组，避免后续协议重复查询同一设备。 */
static inline void octans_mouse_probe_mark_complete(const octans_hid_info_t *ifaces,
                                                    size_t iface_count, size_t pos,
                                                    const uint8_t *mouse_iface, int *group_hit) {
    for (size_t other = 0; other < iface_count; ++other)
        if (mouse_iface[other] && !strcmp(ifaces[pos].group_key, ifaces[other].group_key))
            group_hit[other] = 1;
}

#endif /* OCTANS_MOUSE_PROBE_H */
