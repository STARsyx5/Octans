#include <stdio.h>
#include <string.h>

#include "atk_model.h"
#include "family_request.h"
#include "merge.h"

static int g_checks = 0;
#define CHECK(expr) do { \
    ++g_checks; \
    if (!(expr)) { \
        fprintf(stderr, "第 %d 项检查失败：%s（第 %d 行）\n", g_checks, #expr, __LINE__); \
        return 1; \
    } \
} while (0)

static const proto_entry_t *FindEntry(const octans_hid_info_t &info) {
    for (size_t i = 0; i < g_protocols_count; ++i)
        if (octans_proto_matches_iface(&g_protocols[i], &info)) return &g_protocols[i];
    return nullptr;
}

static void SetCrc(uint8_t frame[17]) {
    frame[16] = octans_crc_compx(frame);
}

int main() {
    uint8_t request[17];
    octans_atk_build_compx_model(request);
    CHECK(request[0] == 0x08);
    CHECK(request[1] == 0x10);
    CHECK(request[16] == 0x3D);

    /* 官方 16 字节负载的 [5]/[6]，对应含 RID 的 C 帧 [6]/[7]。 */
    uint8_t response[17] = {0x08, 0x10, 0, 0, 0, 0, 1, 80};
    SetCrc(response);
    octans_atk_model_t model = {};
    CHECK(octans_atk_parse_compx_model(response, sizeof(response), &model));
    CHECK(model.cid == 1 && model.mid == 80);
    CHECK(octans_atk_model_lookup(model.cid, model.mid, &model));
    CHECK(!strcmp(model.name, "ATK ARC 01 ULTIMATE+"));

    response[7] = 21;
    SetCrc(response);
    CHECK(octans_atk_parse_compx_model(response, sizeof(response), &model));
    CHECK(octans_atk_model_lookup(model.cid, model.mid, &model));
    CHECK(!strcmp(model.name, "ATK A9 Air"));
    response[16] ^= 1u;
    CHECK(!octans_atk_parse_compx_model(response, sizeof(response), &model));
    response[16] ^= 1u;
    response[0] = 9;
    SetCrc(response);
    CHECK(octans_atk_parse_compx_model(response, sizeof(response), &model));

    uint8_t nordic[64];
    octans_atk_build_nordic_model(nordic);
    CHECK(nordic[0] == 0x08);
    CHECK(nordic[2] == 0x72);
    CHECK(nordic[3] == 0x08);
    CHECK(nordic[4] == 0x00);
    CHECK(nordic[5] == 0x01);
    CHECK(nordic[6] == 0x4A);
    CHECK(nordic[7] == 0x06);
    uint8_t sum = 0;
    for (size_t i = 2; i < sizeof(nordic); ++i) sum = (uint8_t)(sum + nordic[i]);
    CHECK(nordic[1] == sum);

    /* 接收器 target=1 的返回帧；Windows HID 路径可能增加一个前导零，
     * 因此协议偏移 N 对应 reply[N + 1]。 */
    uint8_t reply[65] = {0, 8, 0x72, 0, 8, 0, 0x4A, 6, 0, 1, 21, 0, 0, 0};
    CHECK(octans_atk_parse_nordic_model(reply, sizeof(reply), &model));
    CHECK(model.cid == 1 && model.mid == 21);
    CHECK(octans_atk_nordic_model_lookup(model.cid, model.mid, &model));
    CHECK(!strcmp(model.name, "ATK PHANTOM ULTIMATE"));
    CHECK(octans_atk_model_lookup(model.cid, model.mid, &model));
    CHECK(!strcmp(model.name, "ATK A9 Air"));

    reply[6] = 7;
    CHECK(!octans_atk_parse_nordic_model(reply, sizeof(reply), &model));
    reply[6] = 0x4A;

    /* 文档实机布局：[7]=operate，CID 从 [8] 开始。 */
    reply[8] = 0;
    reply[9] = 1;
    reply[10] = 21;
    CHECK(octans_atk_parse_nordic_model(reply, sizeof(reply), &model));
    CHECK(model.cid == 1 && model.mid == 21);

    /* 非成功状态、错误命令回显和截断长度必须拒绝。 */
    reply[3] = 1;
    CHECK(!octans_atk_parse_nordic_model(reply, sizeof(reply), &model));
    reply[3] = 0;
    reply[6] = 0x49;
    CHECK(!octans_atk_parse_nordic_model(reply, sizeof(reply), &model));
    reply[6] = 0x4A;
    CHECK(!octans_atk_parse_nordic_model(reply, 12, &model));

    /* 未确认的 Nordic 编号不能套用 Compx 表。 */
    model = octans_atk_model_t{};
    CHECK(octans_atk_nordic_model_lookup(1, 26, &model));
    CHECK(!strcmp(model.name, "ATK A9 Air"));
    CHECK(octans_atk_nordic_model_lookup(2, 2, &model));
    CHECK(!strcmp(model.name, "ATK A9 SE NK"));
    CHECK(octans_atk_nordic_model_lookup(1, 36, &model));
    CHECK(!strcmp(model.name, "ATK PHANTOM ULTIMATE"));
    CHECK(!octans_atk_nordic_model_lookup(0xFF, 0xFFFFFFFFu, &model));
    CHECK(octans_atk_model_lookup(1, 10, &model));
    CHECK(!strcmp(model.name, "ATK X1 Ultimate 2.0"));
    CHECK(octans_atk_nordic_model_lookup(1, 10, &model));
    CHECK(!strcmp(model.name, "ATK PHANTOM ULTIMATE"));

    /* 同型号两个接收器必须保留各自的物理实例身份。 */
    const uint16_t products[] = {0x1303u, 0x132Au};
    for (uint16_t product : products) {
        octans_hid_info_t info = {};
        info.vid = 0x373Bu;
        info.pid = product;
        info.usage_page = 0xFF02u;
        info.usage = 2;
        info.interface_num = 1;
        info.input_len = info.output_len = 17;
        if (product == 0x132Au) wcscpy(info.product, L"ATK F1 V3 PIKACHU Edition");
        strcpy(info.group_key, "receiver1");
        const proto_entry_t *entry = FindEntry(info);
        CHECK(entry != nullptr);
        if (!entry) return 1;
        const bool wired = (entry->flags & PROTO_F_WIRED) != 0;
        octans_proto_reading_t reading;
        octans_proto_init_reading_from_entry(entry, &info, &reading);
        CHECK(reading.conn == (wired ? OCTANS_CONN_WIRED : OCTANS_CONN_DONGLE_24G));

        response[6] = 1;
        response[7] = wired ? 90u : 80u;
        SetCrc(response);
        CHECK(octans_atk_parse_compx_model(response, sizeof(response), &model));
        CHECK(octans_atk_model_lookup(model.cid, model.mid, &model));
        octans_atk_apply_model(&reading, &model, info.group_key);
        CHECK(!wcscmp(reading.name, wired ? L"ATK F1 V3 PIKACHU Edition" : L"ATK ARC 01 ULTIMATE+"));
        CHECK(reading.merge_by_stable_id);
        CHECK(!strncmp(reading.stable_id, "atk:", 4));
        char first_key[sizeof(reading.stable_id)];
        strcpy(first_key, reading.stable_id);

        strcpy(info.group_key, "receiver2");
        octans_proto_init_reading_from_entry(entry, &info, &reading);
        octans_atk_apply_model(&reading, &model, info.group_key);
        CHECK(strcmp(first_key, reading.stable_id) != 0);

        octans_merge_state_t merge;
        octans_merge_init(&merge);
        octans_proto_reading_t pair[2];
        strcpy(info.group_key, "receiver1");
        octans_proto_init_reading_from_entry(entry, &info, &pair[0]);
        octans_atk_apply_model(&pair[0], &model, info.group_key);
        strcpy(info.group_key, "receiver2");
        octans_proto_init_reading_from_entry(entry, &info, &pair[1]);
        octans_atk_apply_model(&pair[1], &model, info.group_key);
        for (auto &sample : pair) {
            sample.valid = 1;
            sample.battery_percent = 88;
            sample.power_state = OCTANS_PWR_DISCHARGING;
        }
        octans_merge_apply(&merge, pair, 2, 1000);
        octans_device_view_t views[2];
        CHECK(octans_merge_export(&merge, views, 2) == 2);
        CHECK(strcmp(views[0].id, views[1].id) != 0);
    }

    octans_hid_info_t info = {};
    info.vid = 0x373Bu;
    info.pid = 0x12F5u;
    info.usage_page = 0xFF05u;
    info.usage = 1;
    info.interface_num = 3;
    info.input_len = info.output_len = 64;
    strcpy(info.group_key, "nordic1");
    const proto_entry_t *entry = FindEntry(info);
    CHECK(entry != nullptr);
    if (!entry) return 1;
    octans_proto_reading_t reading;
    octans_proto_init_reading_from_entry(entry, &info, &reading);
    /* 保留前导零帧中的命令长度，仅重设协议偏移 [8]/[9] 的 CID/MID。 */
    reply[9] = 1;
    reply[10] = 21;
    CHECK(octans_atk_parse_nordic_model(reply, sizeof(reply), &model));
    CHECK(octans_atk_nordic_model_lookup(model.cid, model.mid, &model));
    octans_atk_apply_model(&reading, &model, info.group_key);
    CHECK(!wcscmp(reading.name, L"ATK PHANTOM ULTIMATE"));
    CHECK(reading.merge_by_stable_id);
    CHECK(!strncmp(reading.stable_id, "atk:", 4));

    /* 查询成功、超时和未知型号必须复用同一物理身份，不能多出一张卡片。 */
    char known_id[sizeof(reading.stable_id)];
    char failed_id[sizeof(reading.stable_id)];
    char unknown_id[sizeof(reading.stable_id)];
    strcpy(known_id, reading.stable_id);
    strcpy(info.group_key, "nordic1");
    octans_proto_reading_t failed;
    octans_proto_init_reading_from_entry(entry, &info, &failed);
    octans_atk_apply_model(&failed, nullptr, nullptr);
    strcpy(failed_id, failed.stable_id);
    octans_proto_reading_t unknown;
    octans_proto_init_reading_from_entry(entry, &info, &unknown);
    octans_atk_apply_model(&unknown, nullptr, nullptr);
    strcpy(unknown_id, unknown.stable_id);
    CHECK(!strcmp(known_id, failed_id));
    CHECK(!strcmp(known_id, unknown_id));

    /* 两只同型号 Nordic 接收器同样必须保留各自的卡片。 */
    strcpy(info.group_key, "nordic1");
    octans_proto_reading_t nordic_pair[2];
    octans_proto_init_reading_from_entry(entry, &info, &nordic_pair[0]);
    octans_atk_apply_model(&nordic_pair[0], &model, info.group_key);
    strcpy(info.group_key, "nordic2");
    octans_proto_init_reading_from_entry(entry, &info, &nordic_pair[1]);
    octans_atk_apply_model(&nordic_pair[1], &model, info.group_key);
    CHECK(strcmp(nordic_pair[0].stable_id, nordic_pair[1].stable_id) != 0);
    for (auto &sample : nordic_pair) {
        sample.valid = 1;
        sample.battery_percent = 91;
        sample.power_state = OCTANS_PWR_DISCHARGING;
    }
    octans_merge_state_t nordic_merge;
    octans_merge_init(&nordic_merge);
    octans_merge_apply(&nordic_merge, nordic_pair, 2, 1000);
    octans_device_view_t nordic_views[2];
    CHECK(octans_merge_export(&nordic_merge, nordic_views, 2) == 2);
    CHECK(strcmp(nordic_views[0].id, nordic_views[1].id) != 0);

    /* 长物理路径也必须生成不重复、不截断的固定长度身份。 */
    char long_key[128];
    memset(long_key, 'x', sizeof(long_key) - 1u);
    long_key[sizeof(long_key) - 1u] = '\0';
    char long_id[sizeof(reading.stable_id)];
    char other_long_id[sizeof(reading.stable_id)];
    octans_atk_format_stable_id(long_key, long_id, sizeof(long_id));
    long_key[0] = 'y';
    octans_atk_format_stable_id(long_key, other_long_id, sizeof(other_long_id));
    CHECK(strlen(long_id) == strlen("atk:0123456789abcdef"));
    CHECK(strcmp(long_id, other_long_id) != 0);

    printf("ATK 型号读取检查通过，共 %d 项\n", g_checks);
    return 0;
}
