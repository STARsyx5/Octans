#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include <windows.h>
#include <cfgmgr32.h>

#include "../engine/misiom.h"
#include "../core/hid_dev.h"
#include "../core/hid_parse.h"

static int writes, reads, features, opens, closes, timeouts, paused;
static int standard_percent = 52;
static int xmos_battery = -1, xmos_offline;
static const wchar_t *last_path;

static int mock_usb_group(const wchar_t *path, char out[64]) {
    if (wcsstr(path, L"aaaa")) strcpy(out, "aries@11111111");
    else if (wcsstr(path, L"bbbb")) strcpy(out, "aries@22222222");
    else strcpy(out, "alpha@33333333");
    return 1;
}

static int mock_paused(void) { return paused; }

static int mock_open(const wchar_t *path, int write, int read, octans_hid_dev_t *device) {
    ++opens;
    last_path = path;
    memset(device, 0, sizeof(*device));
    device->can_read = read;
    device->can_write = write;
    device->input_len = device->output_len = 64;
    device->h_read = (void *)(uintptr_t)(wcsstr(path, L"xmosctl") ? 1u : 2u);
    return 0;
}

static void mock_close(octans_hid_dev_t *device) {
    (void)device;
    ++closes;
}

static int mock_write(octans_hid_dev_t *device, const uint8_t *request, size_t length) {
    assert(device->can_write && length == 64 && request[0] == 0x55 && request[1] == 0x70);
    for (size_t pos = 2; pos < length; ++pos) assert(!request[pos]);
    ++writes;
    return 0;
}

static int mock_read(octans_hid_dev_t *device, uint8_t *reply, size_t length, uint32_t wait) {
    assert(device->can_read && wait && wait <= 1500 && length == 64);
    ++reads;
    if (timeouts) return 0;
    memset(reply, 0, length);
    reply[0] = 0x55;
    reply[1] = 0x70;
    reply[2] = wcsstr(last_path, L"aaaa") ? 0u : 98u;
    return 64;
}

static int mock_standard(octans_hid_dev_t *device, int *percent, int *signal,
                         uint16_t *page, uint16_t *usage) {
    (void)page;
    (void)usage;
    assert(!device->can_write);
    ++features;
    *percent = standard_percent;
    *signal = -1;
    return *percent >= 0 ? 0 : -1;
}

static int mock_list_size(unsigned long *count, LPGUID guid, DEVINSTID_W id, unsigned long flags) {
    (void)id;
    (void)flags;
    *count = guid && guid->Data1 == 0x6994AD04u ? 2048u : 1u;
    return 0;
}

static int mock_list(LPGUID guid, DEVINSTID_W id, wchar_t *buf, unsigned long length,
                     unsigned long flags) {
    (void)id;
    (void)flags;
    if (!guid || guid->Data1 != 0x6994AD04u) {
        assert(length >= 1u);
        buf[0] = L'\0';
        return 0;
    }
    static const wchar_t paths[3][512] = {
        L"\\\\?\\usb#vid_39a5&pid_3d21&mi_01#7&aaaa#{6994ad04-93ef-11d0-a3cc-00a0c9223196}\\xmosctl",
        L"\\\\?\\usb#vid_39a5&pid_3d21&mi_01#7&bbbb#{6994ad04-93ef-11d0-a3cc-00a0c9223196}\\xmosctl",
        L"\\\\?\\usb#vid_39a5&pid_3ff1&mi_00#6&cccc#{6994ad04-93ef-11d0-a3cc-00a0c9223196}\\xmosctl"
    };
    size_t needed = 0;
    for (size_t i = 0; i < 3; ++i) needed += wcslen(paths[i]) + 1u;
    assert(length >= needed + 1u);
    size_t pos = 0;
    for (size_t i = 0; i < 3; ++i) {
        size_t len = wcslen(paths[i]);
        memcpy(buf + pos, paths[i], (len + 1u) * sizeof(wchar_t));
        pos += len + 1u;
    }
    buf[pos] = L'\0';
    return 0;
}

static HANDLE mock_create(const wchar_t *path, unsigned long access, unsigned long share,
                          void *security, unsigned long disposition, unsigned long flags,
                          void *template) {
    (void)access;
    (void)share;
    (void)security;
    (void)disposition;
    (void)flags;
    (void)template;
    assert(path && wcsstr(path, L"xmosctl"));
    return (HANDLE)(uintptr_t)1u;
}

static int mock_ioctl(HANDLE handle, unsigned long code, void *input, unsigned long input_len,
                      void *output, unsigned long output_len, unsigned long *returned, void *overlapped) {
    (void)handle;
    (void)code;
    (void)input;
    (void)input_len;
    (void)output_len;
    (void)overlapped;
    assert(output && returned);
    uint8_t *reply = output;
    memset(reply, 0, 64u);
    if (xmos_offline) {
        *returned = 2u;
        return 1;
    }
    if (xmos_battery < 0) return 0;
    reply[0] = 0x87u;
    reply[1] = (uint8_t)xmos_battery;
    *returned = 2u;
    return 1;
}

static int mock_close_handle(HANDLE handle) {
    assert(handle == (HANDLE)(uintptr_t)1u);
    return 1;
}

#define octans_usb_interface_group mock_usb_group
#define octans_hid_paused mock_paused
#define octans_hid_open mock_open
#define octans_hid_close mock_close
#define octans_hid_write_output_intr_only mock_write
#define octans_hid_read_input mock_read
#define octans_hid_read_std_battery mock_standard
#define CM_Get_Device_Interface_List_SizeW mock_list_size
#define CM_Get_Device_Interface_ListW mock_list
#define CreateFileW mock_create
#define DeviceIoControl mock_ioctl
#define CloseHandle mock_close_handle
#include "../engine/misiom.c"

static int only_selected(void *ctx, const char *id) { return !strcmp(ctx, id); }

int main(void) {
    static const wchar_t path_a[] = L"\\\\?\\usb#vid_39a5&pid_3d21&mi_01#7&aaaa#{6994ad04-93ef-11d0-a3cc-00a0c9223196}\\xmosctl";
    static const wchar_t path_b[] = L"\\\\?\\usb#vid_39a5&pid_3d21&mi_01#7&bbbb#{6994ad04-93ef-11d0-a3cc-00a0c9223196}\\xmosctl";
    static const wchar_t path_c[] = L"\\\\?\\usb#vid_39a5&pid_3ff1&mi_00#6&cccc#{6994ad04-93ef-11d0-a3cc-00a0c9223196}\\xmosctl";
    octans_hid_info_t ifaces[5] = {0};
    wcsncpy(ifaces[0].path, path_a, ARRAYSIZE(ifaces[0].path) - 1u);
    ifaces[0].vid = 0x39A5u;
    ifaces[0].pid = 0x3D21u;
    ifaces[0].usage_page = 0xFF90u;
    ifaces[0].usage = 1u;
    ifaces[0].input_len = ifaces[0].output_len = 64u;
    strcpy(ifaces[0].group_key, "aries@11111111");
    ifaces[1] = ifaces[0];
    wcsncpy(ifaces[1].path, path_b, ARRAYSIZE(ifaces[1].path) - 1u);
    strcpy(ifaces[1].group_key, "aries@22222222");
    ifaces[2] = ifaces[0];
    wcsncpy(ifaces[2].path, path_c, ARRAYSIZE(ifaces[2].path) - 1u);
    ifaces[2].pid = 0x3FF1u;
    ifaces[2].usage = 2u;
    ifaces[2].feature_len = 32u;
    ifaces[2].num_feature_value_caps = 1u;
    strcpy(ifaces[2].group_key, "alpha@33333333");
    ifaces[3] = ifaces[2];
    ifaces[3].vid = 0x3206u;
    ifaces[3].pid = 0x7033u;
    strcpy(ifaces[3].group_key, "unknown@44444444");
    ifaces[4] = ifaces[0];
    ifaces[4].usage = 2u;
    ifaces[4].feature_len = 32u;
    ifaces[4].num_feature_value_caps = 1u;

    int hit[5] = {0};
    octans_proto_reading_t out[5];
    assert(octans_misiom_poll_all(NULL, ifaces, 5, hit, out, 5, NULL, NULL) == 3);
    assert(hit[0] && hit[1] && hit[2] && !hit[3] && hit[4]);
    assert(writes == 2 && reads == 2 && features == 1 && opens == closes);
    assert(out[0].battery_percent == 0 && out[0].valid && out[0].kind == OCTANS_DEV_HEADSET);
    assert(out[1].battery_percent == 98 && out[2].battery_percent == 52);
    assert(!wcscmp(out[2].name, L"Misiom Alpha Pro"));
    assert(strcmp(out[0].stable_id, out[1].stable_id) != 0);
    assert(out[0].merge_by_stable_id && !strcmp(out[0].poll_group, out[0].stable_id));

    char first[64], second[64];
    strcpy(first, out[0].stable_id);
    strcpy(second, out[1].stable_id);
    assert(octans_misiom_poll_all(NULL, ifaces, 5, NULL, out, 5, only_selected, second) == 1);
    assert(writes == 3 && features == 1 && wcsstr(last_path, L"bbbb"));
    assert(!octans_misiom_poll_all(NULL, ifaces, 5, NULL, out, 5, only_selected, "missing"));

    static octans_merge_state_t schedule;
    octans_merge_init(&schedule);
    schedule.slots[0].in_use = schedule.slots[0].poll_deferred = 1;
    strcpy(schedule.slots[0].poll_group[0], second);
    assert(!octans_misiom_poll_all(&schedule, ifaces, 5, NULL, out, 5, only_selected, second));
    assert(writes == 3 && features == 1);

    timeouts = 1;
    assert(octans_misiom_poll_all(NULL, ifaces, 5, NULL, out, 5, only_selected, first) == 1);
    assert(out[0].battery_percent == 52 && !strcmp(out[0].stable_id, first));
    assert(features == 2 && writes == 4 && opens == closes);
    timeouts = 1;
    standard_percent = 0;
    assert(octans_misiom_poll_all(NULL, ifaces, 5, NULL, out, 5, only_selected, first) == 1);
    assert(out[0].battery_percent == 0 && out[0].valid && features == 3);
    timeouts = 0;
    standard_percent = 52;

    /* XMOS 成功解析后必须保留电量，不能被后续初始化清空。
     * 此场景不提供 Aries 与标准 HID 接口，确保不会先被 Aries 成功查询抢先。 */
    octans_hid_info_t xmos_only[1];
    xmos_only[0] = ifaces[0];
    xmos_only[0].usage = 2u;
    xmos_battery = 67;
    assert(octans_misiom_poll_all(NULL, xmos_only, 1, NULL, out, 5, only_selected, first) == 1);
    assert(out[0].valid && out[0].battery_percent == 67 && !strcmp(out[0].source_tag, "misiom_xmosctl"));
    assert(features == 3 && opens == closes);
    xmos_battery = -1;
    xmos_offline = 1;
    assert(octans_misiom_poll_all(NULL, xmos_only, 1, NULL, out, 5, only_selected, first) == 1);
    assert(out[0].offline && out[0].power_state == OCTANS_PWR_OFFLINE && !out[0].valid);
    xmos_offline = 0;

    uint8_t reply[64] = {0x55u, 0x70u, 0u};
    octans_proto_reading_t parsed;
    octans_reading_init(&parsed);
    assert(octans_misiom_parse_aries(reply, sizeof(reply), &parsed));
    assert(parsed.valid && parsed.battery_percent == 0);
    reply[2] = 101u;
    assert(!octans_misiom_parse_aries(reply, sizeof(reply), &parsed));
    assert(!octans_misiom_parse_aries(reply, sizeof(reply) - 1u, &parsed));

    paused = 1;
    assert(!octans_misiom_poll_all(NULL, ifaces, 5, NULL, out, 5, NULL, NULL));
    paused = 0;
    assert(opens == closes);
    printf("觅声模拟检查通过：写入=%d，读取=%d，标准电量=%d，打开=%d，关闭=%d\n",
           writes, reads, features, opens, closes);
    return 0;
}
