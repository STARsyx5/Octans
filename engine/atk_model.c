#include "atk_model.h"

#include <string.h>
#include <stdio.h>

typedef struct atk_model_row {
    uint8_t cid;
    uint32_t mid;
    const char *name;
} atk_model_row_t;

static const atk_model_row_t k_models[] = {
    {1, 2, "ATK Duckbill Ultra"},
    {1, 3, "ATK A9 Ultimate"},
    {1, 4, "ATK ZERO EX"},
    {1, 5, "ATK Y9 Ultimate"},
    {1, 6, "ATK A9 ULTRA MAX 2.0"},
    {1, 7, "ATK F1 EXTREME 2.0"},
    {1, 8, "ATK F1 Ultimate 2.0"},
    {1, 9, "ATK X1 EXTREME 2.0"},
    {1, 10, "ATK X1 Ultimate 2.0"},
    {1, 11, "ATK X1 Ultra Max 2.0"},
    {1, 12, "ATK F1 Ultra Max 2.0"},
    {1, 13, "ATK F1 LEVIATAN 2.0"},
    {1, 15, "ATK A9 Ultra Max 2.0 Tri-Mode"},
    {1, 16, "ATK U2 Ultimate 2.0"},
    {1, 17, "ATK U2 Mini 2.0"},
    {1, 18, "ATK U2 Ultra Max 2.0"},
    {1, 19, "ATK Z1 Ultimate 2.0"},
    {1, 20, "VXE R1 Ultra"},
    {1, 21, "ATK A9 Air"},
    {1, 22, "ATK X1 EXTREME GT"},
    {1, 23, "ATK Ghost EXTREME"},
    {1, 24, "ATK Ghost Ultimate"},
    {1, 25, "ATK Duckbill EXTREME"},
    {1, 26, "ATK ZERO"},
    {1, 27, "ATK A9 Mini"},
    {1, 28, "ATK A9 Mini"},
    {1, 30, "ATK PHANTOM EXTREME"},
    {1, 31, "ATK A9 Mini +"},
    {1, 32, "ATK X1 Ultra Max 2.0"},
    {1, 33, "ATK F1 Ultra Max 2.0"},
    {1, 37, "ATK A9 Ultra Max 2.0 Tri-Mode"},
    {1, 38, "ATK A9 ULTRA MAX 2.0"},
    {1, 39, "ATK A9 Ultimate +"},
    {1, 40, "ATK A9 Air +"},
    {1, 42, "ATK X1 Air +"},
    {1, 45, "ATK X1 EXTREME 2.0 +"},
    {1, 46, "ATK X1 Ultimate 2.0 +"},
    {1, 47, "ATK ZERO EX +"},
    {1, 48, "ATK Ghost EXTREME +"},
    {1, 49, "ATK Ghost Ultimate +"},
    {1, 50, "ATK U2 Ultimate 2.0 +"},
    {1, 51, "ATK U2 Mini 2.0 +"},
    {1, 52, "ATK A9 Mini +"},
    {1, 53, "ATK A9 Ultimate +"},
    {1, 54, "ATK A9 Air +"},
    {1, 55, "ATK PHANTOM ULTIMATE"},
    {1, 58, "ATK F1 V3 EXTREME +"},
    {1, 59, "ATK F1 Ultimate 2.0 +"},
    {1, 60, "ATK F1 V3 LEVIATAN +"},
    {1, 61, "ATK X1 Air +"},
    {1, 62, "ATK F1 V3 ULTIMATE +"},
    {1, 63, "ATK F1 V3 ULTIMATE +"},
    {1, 64, "ATK F1 V3 ULTIMATE +"},
    {1, 66, "ATK Y9 Ultimate +"},
    {1, 67, "ATK Z1 Ultimate 2.0 +"},
    {1, 71, "ATK A9 Wireless Charging"},
    {1, 75, "ATK A9 Ultimate Silent"},
    {1, 76, "ATK X1 Ultimate 2.0 Silent"},
    {1, 80, "ATK ARC 01 ULTIMATE+"},
    {1, 84, "Mouse"},
    {1, 85, "ATK F1 V3 ULTIMATE"},
    {1, 86, "Mouse"},
    {1, 87, "ATK X1 Ultra Max 2.0"},
    {1, 88, "Mouse"},
    {1, 90, "ATK F1 V3 PIKACHU Edition"},
    {1, 91, "ATK A9 Mini SPRIGATITO Edition"},
    {1, 92, "Mouse"},
    {1, 94, "Mouse"},
    {1, 95, "Mouse"},
    {2, 1, "ATK Dragonfly F1 PRO"},
    {2, 2, "ATK Dragonfly F1 PRO"},
    {2, 3, "ATK Dragonfly F1 PRO MAX"},
    {2, 4, "ATK Dragonfly F1 PRO MAX"},
    {2, 5, "ATK Dragonfly F1 MOBA"},
    {2, 6, "ATK Dragonfly F1 MOBA"},
    {2, 7, "VXE R1 PRO"},
    {2, 8, "VXE R1 PRO"},
    {2, 11, "VXE R1"},
    {2, 12, "VXE R1"},
    {2, 19, "ATK Dragonfly F1S"},
    {2, 20, "ATK Dragonfly Dragonfly F1S"},
    {2, 27, "VXE R1 PRO MAX"},
    {2, 28, "VXE R1 PRO MAX"},
    {2, 29, "VXE R1SE"},
    {2, 30, "VXE R1SE"},
    {2, 31, "VXE R1SE+"},
    {2, 32, "VXE R1SE+"},
    {2, 33, "ATK Dragonfly F1 MOBA"},
    {2, 34, "VXE R1 PRO MAX"},
    {2, 36, "ATK F1 PRO"},
    {2, 37, "ATK F1 PRO MAX"},
    {2, 38, "ATK X1 PRO"},
    {2, 39, "ATK X1 PRO MAX"},
    {2, 40, "ATK Z1 PRO"},
    {2, 41, "ATK Z1 PRO MAX"},
    {2, 42, "ATK F1 Ultimate"},
    {2, 43, "ATK X1 Ultra"},
    {2, 44, "ATK FIERCE X"},
    {2, 45, "ATK F1 Ultra"},
    {2, 46, "ATK X1 Ultimate"},
    {2, 47, "MAD R MAJOR"},
    {2, 48, "ATK Dragonfly F1 PRO MAX Elden"},
    {2, 49, "MAD R"},
    {2, 50, "ATK F1 EXTREME"},
    {2, 52, "ATK Dragonfly F1 PRO MAX JOJO"},
    {2, 53, "ATK Z1 Ultra"},
    {2, 54, "MAD R +"},
    {2, 55, "MAD R MAJOR+"},
    {2, 56, "ATK F1 LEVIATAN"},
    {2, 57, "VXE R1 NK"},
    {2, 63, "VXE R1S+"},
    {2, 64, "ATK U2 MINI"},
    {2, 65, "ATK U2 Ultimate"},
    {2, 66, "ATK U2 Ultra"},
    {2, 67, "VXE R1 NK"},
    {2, 70, "ATK X1 EXTREME"},
    {2, 72, "VXE V3 NK"},
    {2, 73, "VXE V3 PRO NK"},
    {2, 76, "ATK X1 S NK"},
    {2, 77, "ATK X1 SE NK"},
    {2, 78, "ATK U2 Plus NK"},
    {2, 79, "ATK U2 NK"},
    {2, 83, "ATK A9 Plus NK"},
    {2, 84, "ATK A9 NK"},
    {2, 85, "ATK A9 Pro Max"},
    {2, 87, "ATK A9 Ultra"},
    {2, 88, "ATK A9 SE NK"},
    {2, 89, "ATK X1 Lite"},
    {2, 90, "ATK X1E"},
    {2, 92, "ATK U2 SE NK"},
    {2, 93, "DRAGONFLY F1 V2 Plus NK"},
    {2, 94, "DRAGONFLY F1 V2 NK"},
    {2, 95, "DRAGONFLY F1 V2 SE NK"},
    {2, 96, "ATK Y9 Plus NK"},
    {2, 97, "ATK Y9 NK"},
    {2, 98, "ATK Y9 SE NK"},
    {2, 99, "ATK A9"},
    {2, 100, "ATK U2 Pro Max"},
    {2, 104, "ATK Dragonfly F1 PRO"},
    {2, 105, "ATK Dragonfly F1 PRO MAX"},
    {2, 106, "ATK Dragonfly F1 MOBA"},
    {2, 107, "ATK A9 X"},
    {2, 108, "ATK Y9 PRO MAX"},
    {2, 109, "ATK U2"},
    {2, 110, "DRAGONFLY F1 V2 PRO MAX"},
    {2, 114, "VXE R1 UlTRA"},
    {2, 115, "ATK A9 NB ULTRA"},
    {2, 116, "VXE R1SE+"},
    {2, 117, "VXE R1 S NK"},
    {2, 120, "ATK A9 NB"},
    {2, 121, "VXE X3"},
    {2, 122, "VXE X3 Pro"},
    {2, 123, "VXE X3 Turbo"},
    {2, 124, "ATK U2 Plus NK"},
    {2, 125, "VXE R1 PRO"},
    {2, 126, "VXE R1 PRO MAX"},
    {2, 127, "VXE R1"},
    {2, 128, "ATK U2 Pro Max"},
    {2, 129, "ATK A9 NB ULTRA +"},
    {2, 130, "VXE R1SE+ Silent"},
    {2, 131, "Flow 7"},
    {2, 132, "ATK X1 S NK"},
    {2, 133, "MAD R+"},
    {2, 134, "ATK A9 MAG"},
    {2, 135, "ATK X1 MAG"},
    {2, 136, "VXE R1SE+"},
    {2, 137, "VXE R1SE+ Silent"},
};

static const atk_model_row_t k_nordic_models[] = {
    {1, 1, "ATK ZERO"},
    {1, 2, "ATK A9 Ultimate 3.0"},
    {1, 3, "ATK Ghost Ultimate"},
    {1, 4, "ATK A9 Mini +"},
    {1, 6, "ATK A9 Air +"},
    {1, 7, "ATK A9 ULTRA MAX 2.0"},
    {1, 8, "ATK ZERO +"},
    {1, 9, "ATK A9 Ultimate +"},
    {1, 10, "ATK PHANTOM ULTIMATE"},
    {1, 11, "Mouse"},
    {1, 12, "ATK X1 ULTIMATE 2.0+"},
    {1, 13, "ATK X1 Ultra Max 2.0 + Tri-Mode"},
    {1, 14, "ATK X1 Air+"},
    {1, 15, "ATK A9 Ultimate +"},
    {1, 16, "ATK A9 Mini"},
    {1, 17, "ATK F1 V3 ULTIMATE+"},
    {1, 18, "ATK F1 V3 ULTIMATE+"},
    {1, 19, "ATK F1 V3 ULTRA MAX"},
    {1, 20, "Mouse"},
    {1, 21, "ATK PHANTOM ULTIMATE"},
    {1, 22, "ATK A9 Ultimate"},
    {1, 23, "Mouse"},
    {1, 24, "ATK ZERO + GENGAR EDITION"},
    {1, 25, "Mouse"},
    {1, 26, "ATK A9 Air"},
    {1, 27, "ATK F1 V3 ULTIMATE"},
    {1, 28, "ATK F1 V3 ULTIMATE+"},
    {1, 29, "Mouse"},
    {1, 30, "Mouse"},
    {1, 31, "Mouse"},
    {1, 33, "Mouse"},
    {1, 34, "Mouse"},
    {1, 35, "ATK Flux 9"},
    {1, 36, "ATK PHANTOM ULTIMATE"},
    {1, 38, "Mouse"},
    {1, 40, "Mouse"},
    {1, 42, "ATK Flux 9 EX"},
    {2, 1, "ATK A9 Pro Max 2.0 NK"},
    {2, 2, "ATK A9 SE NK"},
    {2, 3, "ATK A9 2.0 NK"},
    {2, 4, "ATK A9 Plus NK"},
    {2, 5, "VXE V3 NK"},
    {2, 6, "VXE V3 PRO NK"},
    {2, 7, "VXE V3 Plus"},
    {2, 8, "VXE R1 NK"},
    {2, 9, "VXE R1 S NK"},
    {2, 13, "ATK A9 Plus NK"},
    {2, 14, "ATK A9 Pro Max 2.0 NK"},
    {2, 15, "VXE V3 PRO Max"},
    {2, 16, "ATK X1 SE Nearlink"},
    {2, 17, "VXE R1 PRO MAX 2.0 NK"},
    {2, 18, "Mouse"},
    {2, 19, "VXE R2 SE NK"},
    {2, 20, "ATK A9 NB ULTRA"},
    {2, 21, "VXE V3 NK"},
    {2, 22, "VXE R1 SE+"},
    {2, 23, "Mouse"},
    {2, 25, "ATK U2 Plus NK"},
    {2, 26, "ATK A9 Plus NK"},
    {2, 27, "ATK A9 Pro Max 2.0 NK"},
    {2, 28, "VXE R1 NK"},
    {2, 29, "ATK A9 3.0 NK"},
    {2, 30, "VXE V3 PRO NK"},
    {2, 31, "VXE R1 S NK"},
    {2, 32, "ATK A9 SE 3.0 NK"},
    {2, 33, "ATK X1 SE NK"},
    {2, 34, "ATK A9 Plus 3.0 NK"},
    {2, 35, "ATK A9 Pro Max 3.0 NK"},
    {2, 36, "Mouse"},
    {2, 37, "Mouse"},
    {2, 38, "ATK A9 3.0 NK"},
    {2, 39, "ATK A9 SE 3.0 NK"},
    {2, 40, "ATK A9 Plus 3.0 NK"},
    {2, 41, "ATK A9 Pro Max 3.0 NK"},
    {2, 42, "VXE R1 SE+"},
    {2, 43, "VXE R1 NK"},
    {2, 44, "VXE R1 S NK"},
    {2, 45, "VXE V3 NK"},
    {2, 46, "VXE V3 Pro NK"},
    {2, 47, "Mouse"},
    {2, 48, "VXE V3 Silent NK"},
    {2, 49, "VXE V3 Pro Silent NK "},
    {2, 50, "ATK X1 V3 SE NK"},
    {2, 51, "VXE V3 Silent NK"},
    {2, 52, "VXE V3 Pro Tact NK"},
    {5, 3, "Mouse"},
    {8, 1, "ATK ZERO +"},
};

static uint8_t compx_crc(const uint8_t frame[16]) {
    uint8_t sum = 0;
    for (size_t i = 0; i < 16u; ++i) sum = (uint8_t)(sum + frame[i]);
    return (uint8_t)(0x55u - sum);
}

static uint8_t nordic_checksum(const uint8_t frame[64]) {
    uint8_t sum = 0;
    for (size_t i = 2u; i < 64u; ++i) sum = (uint8_t)(sum + frame[i]);
    return sum;
}

static const uint8_t *unwrap_nordic(const uint8_t *buf, size_t *len) {
    if (buf && len && *len >= 9u && buf[0] == 0u && buf[1] == 8u) {
        *len -= 1u;
        return buf + 1u;
    }
    return buf;
}

void octans_atk_build_compx_model(uint8_t out17[17]) {
    memset(out17, 0, 17u);
    out17[0] = 0x08u;
    out17[1] = 0x10u;
    out17[16] = compx_crc(out17);
}

int octans_atk_parse_compx_model(const uint8_t *buf, size_t len, octans_atk_model_t *out) {
    if (!buf || !out || len != 17u || (buf[0] != 0x08u && buf[0] != 0x09u) || buf[1] != 0x10u) return 0;
    uint8_t normalized[16];
    memcpy(normalized, buf, sizeof(normalized));
    normalized[0] = 0x08u;
    if (buf[16] != compx_crc(buf) && buf[16] != compx_crc(normalized)) return 0;
    out->cid = buf[6];
    out->mid = buf[7];
    return out->cid != 0u && out->mid != 0u;
}

void octans_atk_build_nordic_model(uint8_t out64[64]) {
    memset(out64, 0, 64u);
    out64[0] = 0x08u;
    out64[2] = 0x72u;
    out64[3] = 0x08u;
    out64[5] = 0x01u;
    out64[6] = 0x4Au;
    out64[7] = 0x06u;
    out64[1] = nordic_checksum(out64);
}

int octans_atk_parse_nordic_model(const uint8_t *buf, size_t len, octans_atk_model_t *out) {
    const uint8_t *data = unwrap_nordic(buf, &len);
    if (!data || !out || len < 13u || data[0] != 0x08u || data[1] != 0x72u ||
        data[2] != 0u || data[5] != 0x4Au || data[6] != 0x06u || data[7] != 0u) return 0;
    /* 官方 HUB 与实机帧均把 CID 放在 [8]，MID 放在 [9..12]。 */
    const size_t cid_offset = 8u;
    if (cid_offset + 5u > len) return 0;
    out->cid = data[cid_offset];
    out->mid = (uint32_t)data[cid_offset + 1u] | ((uint32_t)data[cid_offset + 2u] << 8) |
               ((uint32_t)data[cid_offset + 3u] << 16) | ((uint32_t)data[cid_offset + 4u] << 24);
    return out->cid != 0u && out->mid != 0u;
}

static const char *model_brand(const atk_model_row_t *row) {
    return row->cid == 2u && strncmp(row->name, "VXE", 3u) == 0 ? "VXE" : "ATK";
}

int octans_atk_model_lookup(uint8_t cid, uint32_t mid, octans_atk_model_t *out) {
    if (!out) return 0;
    for (size_t i = 0; i < sizeof(k_models) / sizeof(k_models[0]); ++i) {
        if (k_models[i].cid == cid && k_models[i].mid == mid) {
            out->cid = cid;
            out->mid = mid;
            out->brand = model_brand(&k_models[i]);
            out->name = k_models[i].name;
            return 1;
        }
    }
    return 0;
}

int octans_atk_nordic_model_lookup(uint8_t cid, uint32_t mid, octans_atk_model_t *out) {
    if (!out) return 0;
    for (size_t i = 0; i < sizeof(k_nordic_models) / sizeof(k_nordic_models[0]); ++i) {
        if (k_nordic_models[i].cid == cid && k_nordic_models[i].mid == mid) {
            out->cid = cid;
            out->mid = mid;
            out->brand = model_brand(&k_nordic_models[i]);
            out->name = k_nordic_models[i].name;
            return 1;
        }
    }
    /* 仅使用 BITMOUSE 自己的完整表；未知编号保留接收器原名。 */
    return 0;
}

void octans_atk_format_stable_id(const char *group_key, char *out, size_t cap) {
    if (!out || cap == 0u) return;
    out[0] = '\0';
    if (!group_key || !group_key[0]) return;
    /* 固定长度物理分组哈希避免长 HID 路径在 64 字节身份槽位中被截断。 */
    uint64_t group_hash = UINT64_C(14695981039346656037);
    for (const unsigned char *p = (const unsigned char *)group_key; *p; ++p) {
        group_hash ^= *p;
        group_hash *= UINT64_C(1099511628211);
    }
    snprintf(out, cap, "atk:%016llx", (unsigned long long)group_hash);
}

void octans_atk_apply_model(octans_proto_reading_t *out, const octans_atk_model_t *model,
                            const char *group_key) {
    if (!out || !model || !model->name || !model->brand) return;
    const size_t brand_cap = sizeof(out->brand) / sizeof(out->brand[0]);
    const size_t name_cap = sizeof(out->name) / sizeof(out->name[0]);
    for (size_t i = 0; i < name_cap; ++i) out->name[i] = L'\0';
    for (size_t i = 0; model->name[i] && i + 1 < name_cap; ++i)
        out->name[i] = (wchar_t)(unsigned char)model->name[i];
    for (size_t i = 0; i < brand_cap; ++i) out->brand[i] = L'\0';
    for (size_t i = 0; model->brand[i] && i + 1 < brand_cap; ++i)
        out->brand[i] = (wchar_t)(unsigned char)model->brand[i];
    octans_atk_format_stable_id(group_key, out->stable_id, sizeof(out->stable_id));
    if (out->stable_id[0]) out->merge_by_stable_id = 1;
}
