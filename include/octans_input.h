#ifndef OCTANS_INPUT_H
#define OCTANS_INPUT_H

#include "octans_ui_api.h"
#include <string.h>

enum {
    OCTANS_FOLLOW_MOUSE = 1,
    OCTANS_FOLLOW_KEYBOARD = 2,
    OCTANS_INPUT_KINDS = OCTANS_FOLLOW_MOUSE | OCTANS_FOLLOW_KEYBOARD,
    OCTANS_ALL_KINDS = (1u << OCTANS_DEV_OTHER) - 1u,
    OCTANS_NON_INPUT_KINDS = OCTANS_ALL_KINDS & ~OCTANS_INPUT_KINDS,
    OCTANS_SHOW_PINS = 1u << OCTANS_DEV_OTHER,
    OCTANS_MOUSE_IDLE_MS = 60000
};

static inline unsigned octans_follow_flag(octans_device_kind_t kind) {
    return kind >= OCTANS_DEV_MOUSE && kind <= OCTANS_DEV_OTHER ? 1u << (kind - 1) : 0u;
}

static inline int octans_category_visible(unsigned mask, octans_device_kind_t kind,
                                           const octans_device_view_t *device) {
    return (mask & OCTANS_NON_INPUT_KINDS & octans_follow_flag(kind)) &&
           device->power_state != OCTANS_PWR_OFFLINE && device->power_state != OCTANS_PWR_SLEEPING &&
           (device->battery_percent >= 0 || device->battery_parts);
}

static inline uint64_t octans_input_key(const wchar_t *path) {
    uint64_t hash = 14695981039346656037ULL;
    if (!path || !*path) return 0;
    while (*path && !(path[0] == L'#' && path[1] == L'{')) {
        wchar_t ch = *path++;
        if (ch >= L'A' && ch <= L'Z') ch += L'a' - L'A';
        hash = (hash ^ (uint16_t)ch) * 1099511628211ULL;
    }
    return hash;
}

static inline int octans_follow_index_with_kinds(const octans_device_view_t *devices,
                                                 const octans_device_kind_t *raw_kinds,
                                                 size_t count, octans_device_kind_t kind,
                                                 const char *active_id) {
    int fallback = -1, best = 0;
    for (size_t index = 0; index < count; ++index) {
        const octans_device_view_t *device = &devices[index];
        octans_device_kind_t actual = raw_kinds ? raw_kinds[index] : device->kind;
        if (actual != kind || device->power_state == OCTANS_PWR_OFFLINE ||
            device->power_state == OCTANS_PWR_SLEEPING) continue;
        int active = active_id && !strcmp(device->id, active_id);
        if (kind == OCTANS_DEV_MOUSE && !active) continue;
        if (device->battery_percent < 0 && !(kind == OCTANS_DEV_MOUSE && active)) continue;
        int score = 1 + active;
        if (score > best) {
            best = score;
            fallback = (int)index;
        }
    }
    return fallback;
}

static inline int octans_follow_index(const octans_device_view_t *devices, size_t count,
                                      octans_device_kind_t kind, const char *active_id) {
    return octans_follow_index_with_kinds(devices, NULL, count, kind, active_id);
}

static inline int octans_id_listed(const char ids[][64], size_t count, const char *id) {
    if (!id || !*id) return 0;
    for (size_t index = 0; index < count; ++index)
        if (!strcmp(ids[index], id)) return 1;
    return 0;
}

static inline int octans_display_allows(const octans_display_scope_t *scope, const char *id,
                                        octans_device_kind_t kind, int active) {
    if (octans_id_listed(scope->hidden, scope->hidden_count, id)) return 0;
    if (scope->panel_open) return 1;
    if (scope->follow_mask & octans_follow_flag(kind)) {
        if (kind != OCTANS_DEV_MOUSE && kind != OCTANS_DEV_KEYBOARD) return 1;
        if (kind == OCTANS_DEV_KEYBOARD && scope->keyboard[0] &&
            !octans_id_listed(scope->hidden, scope->hidden_count, scope->keyboard))
            return !strcmp(id, scope->keyboard);
        return active;
    }
    if (!octans_id_listed(scope->pinned, scope->pinned_count, id)) return 0;
    /* 固定设备是持久显示目标；瞬时快照消失后仍须允许重新发现。 */
    return 1;
}

static inline int octans_display_has_target(const octans_display_scope_t *scope,
                                            int keyboard_active, int mouse_active) {
    if (scope->panel_open || scope->pinned_count || (scope->follow_mask & OCTANS_NON_INPUT_KINDS)) return 1;
    if ((scope->follow_mask & OCTANS_FOLLOW_KEYBOARD) &&
        (keyboard_active || (scope->keyboard[0] &&
         !octans_id_listed(scope->hidden, scope->hidden_count, scope->keyboard)))) return 1;
    return (scope->follow_mask & OCTANS_FOLLOW_MOUSE) && mouse_active;
}

static inline int octans_mouse_recent(uint64_t key, uint64_t last_input, uint64_t now) {
    return key && now - last_input < OCTANS_MOUSE_IDLE_MS;
}

static inline int octans_mouse_visible(const octans_device_view_t *device, const char *active_id) {
    if (device->kind != OCTANS_DEV_MOUSE) return 1;
    if (device->power_state == OCTANS_PWR_SLEEPING || device->power_state == OCTANS_PWR_OFFLINE) return 0;
    return !active_id || (active_id[0] && !strcmp(device->id, active_id));
}

static inline const octans_device_view_t *octans_tray_mouse_with_kinds(const octans_device_view_t *devices,
                                                                      const octans_device_kind_t *raw_kinds,
                                                                      size_t count, const char *active_id,
                                                                      octans_device_view_t *last) {
    if (active_id[0] && strcmp(last->id, active_id)) last->id[0] = '\0';
    const char *target = active_id[0] ? active_id : last->id;
    if (!target[0]) return NULL;
    for (size_t index = 0; index < count; ++index) {
        const octans_device_view_t *device = &devices[index];
        octans_device_kind_t actual = raw_kinds ? raw_kinds[index] : device->kind;
        if (strcmp(device->id, target)) continue;
        if (actual != OCTANS_DEV_MOUSE || device->power_state == OCTANS_PWR_OFFLINE) {
            last->id[0] = '\0';
            return NULL;
        }
        if (device->power_state == OCTANS_PWR_SLEEPING) break;
        if (!last->id[0] || (device->battery_percent >= 0 &&
            (last->battery_percent < 0 || device->updated_ms >= last->updated_ms))) {
            *last = *device;
            last->power_state = OCTANS_PWR_UNKNOWN;
            if (active_id[0]) return device;
        }
        break;
    }
    return last->id[0] ? last : NULL;
}

static inline const octans_device_view_t *octans_tray_mouse(const octans_device_view_t *devices,
                                                           size_t count, const char *active_id,
                                                           octans_device_view_t *last) {
    return octans_tray_mouse_with_kinds(devices, NULL, count, active_id, last);
}

#endif
