#include "mouse_history.h"
#include "octans_input.h"

#include <windows.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

static int history_key(const octans_proto_reading_t *reading, wchar_t key[96]) {
    if (reading->kind != OCTANS_DEV_MOUSE || !reading->input_group[0] || !reading->vid ||
        reading->asleep || reading->offline || reading->power_state == OCTANS_PWR_OFFLINE ||
        reading->power_state == OCTANS_PWR_SLEEPING) return 0;
    if (reading->stable_id[0] &&
        (reading->merge_by_stable_id || !strncmp(reading->stable_id, "hidpp:", 6) ||
         !strncmp(reading->stable_id, "hidpp10:", 8) ||
         !strncmp(reading->stable_id, "rapoo:", 6)))
        return swprintf(key, 96, L"%hs", reading->stable_id) > 0;
    uint64_t hash = UINT64_C(14695981039346656037);
    for (const char *next = reading->input_group; *next; ++next)
        hash = (hash ^ (uint8_t)*next) * UINT64_C(1099511628211);
    return swprintf(key, 96, L"%04x-%04x-%016llx", reading->vid, reading->pid,
                    (unsigned long long)hash) > 0;
}

int octans_mouse_history_save(const wchar_t *path, const octans_proto_reading_t *reading, uint32_t now_s) {
    wchar_t key[96], value[32];
    if (!path || !*path || !now_s || !reading->valid || reading->cached_reading ||
        reading->battery_percent < 0 || reading->battery_percent > 100 || !history_key(reading, key)) return 0;
    swprintf(value, 32, L"%u %d %u", now_s, reading->battery_percent, reading->is_estimated);
    return WritePrivateProfileStringW(L"Mouse", key, value, path) != 0;
}

static int restore_newer_sample(const wchar_t *path, const wchar_t *key,
                                octans_proto_reading_t *reading, uint64_t now_ms, uint32_t now_s) {
    if (!path || !*path) return 0;
    wchar_t value[32], extra;
    DWORD length = GetPrivateProfileStringW(L"Mouse", key, L"", value, 32, path);
    unsigned long long stamp, percent, estimated;
    if (!length || length >= 31 || swscanf(value, L"%10llu %3llu %1llu%lc", &stamp, &percent,
                                           &estimated, &extra) != 3 ||
        stamp > UINT_MAX || stamp <= reading->cached_at_s || stamp > now_s ||
        percent > 100 || estimated > 1) return 0;
    uint64_t age_ms = (uint64_t)(now_s - (uint32_t)stamp) * 1000u;
    reading->cached_tick_ms = age_ms < now_ms ? now_ms - age_ms : 0;
    reading->cached_at_s = (uint32_t)stamp;
    reading->battery_percent = (int8_t)percent;
    reading->voltage_mv = 0;
    reading->is_estimated = (uint8_t)estimated;
    reading->valid = 1;
    reading->link_online = 1;
    reading->cached_reading = 1;
    return 1;
}

int octans_mouse_history_restore(const wchar_t *path, const octans_merge_state_t *merge,
                                 octans_proto_reading_t *reading, uint64_t now_ms, uint32_t now_s) {
    wchar_t key[96];
    if (!now_s || reading->battery_percent >= 0 || !history_key(reading, key)) return 0;
    int retained = octans_merge_retain_mouse(merge, reading, now_ms, UINT64_MAX);
    int recent_live = retained && !reading->cached_at_s && octans_rapoo_air_max_model(reading->vid, reading->pid) &&
                      now_ms - reading->cached_tick_ms < OCTANS_MOUSE_IDLE_MS;
    if (retained && !reading->cached_at_s) {
        uint64_t age = (now_ms - reading->cached_tick_ms) / 1000u;
        if (age < now_s) reading->cached_at_s = now_s - (uint32_t)age;
    }
    if (!restore_newer_sample(path, key, reading, now_ms, now_s)) {
        if (!retained) return 0;
        if (recent_live) {
            reading->cached_at_s = 0;
            return 1;
        }
    }
    /* 磁盘样本没有电源状态；保留内存槽位已确认的充电状态。 */
    return 1;
}

int octans_mouse_prepare_pending(const wchar_t *path, const octans_merge_state_t *merge,
                                 const char *active_group, octans_proto_reading_t *reading,
                                 uint64_t now_ms, uint32_t now_s) {
    if (!active_group || !*active_group || strcmp(active_group, reading->input_group) ||
        !octans_rapoo_air_max_model(reading->vid, reading->pid) ||
        reading->kind != OCTANS_DEV_MOUSE || reading->valid || reading->asleep || reading->offline ||
        reading->power_state == OCTANS_PWR_SLEEPING || reading->power_state == OCTANS_PWR_OFFLINE) return 0;
    octans_mouse_history_restore(path, merge, reading, now_ms, now_s);
    reading->valid = 1;
    reading->link_online = 1;
    memcpy(reading->poll_group, reading->input_group, sizeof(reading->poll_group));
    return 1;
}
