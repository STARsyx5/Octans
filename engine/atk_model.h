#ifndef OCTANS_ATK_MODEL_H
#define OCTANS_ATK_MODEL_H

#include <stddef.h>
#include <stdint.h>

#include "frame.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct octans_atk_model {
    uint8_t cid;
    uint32_t mid;
    const char *brand;
    const char *name;
} octans_atk_model_t;

void octans_atk_build_compx_model(uint8_t out17[17]);
int octans_atk_parse_compx_model(const uint8_t *buf, size_t len, octans_atk_model_t *out);
void octans_atk_build_nordic_model(uint8_t out64[64]);
int octans_atk_parse_nordic_model(const uint8_t *buf, size_t len, octans_atk_model_t *out);
/* 稳定身份只由 HID 接口的物理分组决定，型号查询失败时也必须保持一致。 */
void octans_atk_format_stable_id(const char *group_key, char *out, size_t cap);
void octans_atk_apply_model(octans_proto_reading_t *out, const octans_atk_model_t *model,
                            const char *group_key);
int octans_atk_model_lookup(uint8_t cid, uint32_t mid, octans_atk_model_t *out);
int octans_atk_nordic_model_lookup(uint8_t cid, uint32_t mid, octans_atk_model_t *out);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif
