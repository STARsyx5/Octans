#ifndef OCTANS_MOUSE_HISTORY_H
#define OCTANS_MOUSE_HISTORY_H

#include "merge.h"

int octans_mouse_history_save(const wchar_t *path, const octans_proto_reading_t *reading, uint32_t now_s);
int octans_mouse_history_restore(const wchar_t *path, const octans_merge_state_t *merge,
                                 octans_proto_reading_t *reading, uint64_t now_ms, uint32_t now_s);
int octans_mouse_prepare_pending(const wchar_t *path, const octans_merge_state_t *merge,
                                 const char *active_group, octans_proto_reading_t *reading,
                                 uint64_t now_ms, uint32_t now_s);

#endif
