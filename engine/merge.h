#ifndef OCTANS_MERGE_H
#define OCTANS_MERGE_H

#include <stddef.h>
#include <stdint.h>

#include "frame.h"
#include "octans_core.h"

struct octans_hid_info;

#ifdef __cplusplus
extern "C" {
#endif

#define OCTANS_ASLEEP_KEEP_MS 300000ULL
#define OCTANS_DEFER_QUIET 2  /* Idle receiver has consumed this polling interval. */

typedef struct octans_device_slot {
    int in_use;
    int drop_when_missing;
    int has_vendor_identity;
    int missed_basilisk;
    int poll_deferred;
    int missed_legion;
    uint64_t poll_due_ms;
    /* A single card may represent both the receiver and charging cable. */
    char poll_group[2][64];
    uint16_t poll_channel[2];
    octans_device_view_t view;
    int retain_when_idle;      /**< 仅被动模式下，设备仍连接时保留最后一次有效电量。 */
    int prune_when_missing;    /**< 仅被动模式的完整枚举确认设备已拔除。 */
    int passive_mode;          /**< 当前槽位按仅被动模式保留，不再套用普通休眠超时。 */
    uint64_t last_seen_ms;
    uint64_t last_valid_ms;
    char last_stable_id[64];
    wchar_t raw_name[64];
    wchar_t alias[64];
} octans_device_slot_t;

typedef struct octans_saved_alias {
    char id[64];
    wchar_t alias[64];
} octans_saved_alias_t;

typedef struct octans_merge_state {
    octans_device_slot_t slots[OCTANS_MAX_DEVICES];
    char pinned_id[64];
    octans_saved_alias_t saved_aliases[OCTANS_MAX_DEVICES];
    size_t saved_alias_count;
} octans_merge_state_t;

/** A nonzero channel identifies a shared receiver slot or OMNI collection. */
int octans_merge_deferred(const octans_merge_state_t *m, const char *group, unsigned channel);

/* Keep the #239 keyboard slot for one idle scan without a new sample. */
int octans_merge_hold_keyboard(octans_merge_state_t *m, const char *group);

/** Initialize merge state. */
void octans_merge_init(octans_merge_state_t *m);

/** Set/clear pinned device ID (shown first). */
void octans_merge_set_pin(octans_merge_state_t *m, const char *device_id);

/** Set user display alias for a device ID. */
int octans_merge_set_alias(octans_merge_state_t *m, const char *device_id, const wchar_t *alias);

/** Apply a batch of raw protocol readings at `now_ms`, deduplicating and retaining sleeping devices. */
void octans_merge_apply(octans_merge_state_t *m,
                        const octans_proto_reading_t *readings,
                        size_t count,
                        uint64_t now_ms);
/** 仅被动模式合并读数，不在不完整枚举或样本缺失时删除卡片。 */
void octans_merge_apply_passive(octans_merge_state_t *m,
                               const octans_proto_reading_t *readings,
                               size_t count,
                               uint64_t now_ms);
void octans_merge_set_retain_when_idle(octans_merge_state_t *m,
                                       const struct octans_hid_info *ifaces,
                                       size_t iface_count);
/** 附加连接状态查询：1 存在，0 不存在，-1 无法判断（无法判断时保守保留）。 */
typedef int (*octans_merge_presence_fn)(const octans_device_slot_t *slot, void *context);
void octans_merge_set_retain_when_idle_ex(octans_merge_state_t *m,
                                         const struct octans_hid_info *ifaces,
                                         size_t iface_count,
                                         octans_merge_presence_fn presence,
                                         void *context);
/** 仅在本轮完整枚举确认连接状态后调用。 */
void octans_merge_prune_missing(octans_merge_state_t *m, uint64_t now_ms);

/** Preview live readings on a disposable copy without aging unrelated devices. */
void octans_merge_apply_preview(octans_merge_state_t *copy, const octans_proto_reading_t *live,
                                size_t count, uint64_t now_ms);

/** Apply a Barracuda reading between complete scans, without aging other slots. */
void octans_merge_apply_barracuda(octans_merge_state_t *m, const octans_proto_reading_t *reading,
                                  uint64_t now_ms);

/** Copy sorted merged snapshots into caller buffer; returns total active count. */
size_t octans_merge_export(const octans_merge_state_t *m,
                           octans_device_view_t *out,
                           size_t max_count);

#ifdef __cplusplus
}
#endif

#endif /* OCTANS_MERGE_H */
