/* Misiom (O HUB) wireless headsets via XMOS/JXi custom audio control driver.
 * Verified by reverse-engineering O HUB-win-1.1.1-x64.exe (shengmang-misiom.inf,
 * windowsUsbControl.js, usbDevice.js) and the misiom.cn managed headphone catalog:
 *   - Discovers \xmosctl interfaces under KSCATEGORY_AUDIO ({6994AD04-...})
 *     or fallback KSCATEGORY_DEVICECONTROL ({50894FA4-...})
 *   - Sends 128-byte packet via DeviceIoControl(IOCTL 0x002214D3) with
 *     LE32 header {23, 67, 23, 0x87, 0, 0, 1} at offsets 0/4/8/12/24
 *   - Reply: [0]=0x87, [1]=1..100 battery %; [0]=0x00, [1]=0x00 headset offline */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cfgmgr32.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

#include "misiom.h"
#include "../core/hid_dev.h"
#include "../core/hid_parse.h"
#include "merge.h"

#define OCTANS_MISIOM_IOCTL 0x002214D3u

static const GUID kMisiomAudioInterfaceGuid = {
    0x6994AD04u, 0x93EFu, 0x11D0u, {0xA3u, 0xCCu, 0x00u, 0xA0u, 0xC9u, 0x22u, 0x31u, 0x96u}
};

static const GUID kMisiomDeviceControlGuid = {
    0x50894FA4u, 0x9206u, 0x4A91u, {0x87u, 0x28u, 0xCFu, 0x6Fu, 0x26u, 0x8Fu, 0x27u, 0x1Du}
};

static const octans_misiom_device_t kMisiomWirelessDevices[] = {
    {0x39A5u, 0x3D21u, "Misiom Aries Pro"},
    {0x39A5u, 0x3D22u, "Misiom Aries Ultra"},
    {0x39A5u, 0x3111u, "Misiom Aries Ultra Base"},
    {0x39A5u, 0x3FF1u, "Misiom Alpha Pro"},
    {0x3206u, 0x7015u, "Misiom Scorpio"},
    {0x3A95u, 0x3EE3u, "Misiom Scorpio Base"},
};

static int hex_nibble_w(wchar_t c) {
    if (c >= L'0' && c <= L'9') return (int)(c - L'0');
    if (c >= L'a' && c <= L'f') return (int)(c - L'a' + 10);
    if (c >= L'A' && c <= L'F') return (int)(c - L'A' + 10);
    return -1;
}

static int parse_u16_hex4_w(const wchar_t *p, uint16_t *out) {
    uint32_t v = 0;
    for (int i = 0; i < 4; ++i) {
        int d = hex_nibble_w(p[i]);
        if (d < 0) return 0;
        v = (v << 4) | (uint32_t)d;
    }
    *out = (uint16_t)v;
    return 1;
}

static const wchar_t *find_substr_ci_w(const wchar_t *hay, const wchar_t *needle) {
    if (!hay || !needle || !needle[0]) return NULL;
    size_t nlen = wcslen(needle);
    for (const wchar_t *p = hay; *p; ++p) {
        if (_wcsnicmp(p, needle, nlen) == 0) return p;
    }
    return NULL;
}

static const octans_misiom_device_t *find_model(uint16_t vid, uint16_t pid) {
    for (size_t index = 0; index < ARRAYSIZE(kMisiomWirelessDevices); ++index) {
        const octans_misiom_device_t *model = &kMisiomWirelessDevices[index];
        if (model->vid == vid && model->pid == pid) return model;
    }
    return NULL;
}

const octans_misiom_device_t *octans_misiom_match_device_path(const wchar_t *path,
                                                              int require_xmosctl_suffix,
                                                              int *out_mi) {
    if (out_mi) *out_mi = -1;
    if (!path || !path[0]) return NULL;

    if (require_xmosctl_suffix) {
        size_t plen = wcslen(path);
        static const wchar_t kSuffix[] = L"\\xmosctl";
        size_t slen = ARRAYSIZE(kSuffix) - 1u;
        if (plen < slen || _wcsicmp(path + plen - slen, kSuffix) != 0) {
            return NULL;
        }
    }

    const wchar_t *vid_pos = find_substr_ci_w(path, L"vid_");
    uint16_t vid = 0;
    if (!vid_pos || wcslen(vid_pos) < 8u || !parse_u16_hex4_w(vid_pos + 4, &vid)) {
        return NULL;
    }

    const wchar_t *pid_pos = vid_pos + 8;
    uint16_t pid = 0;
    if (_wcsnicmp(pid_pos, L"&pid_", 5) || !parse_u16_hex4_w(pid_pos + 5, &pid)) {
        return NULL;
    }

    const wchar_t *mi_pos = pid_pos + 9;
    if (_wcsnicmp(mi_pos, L"&mi_", 4) || wcslen(mi_pos) < 6u || mi_pos[6] != L'#') {
        return NULL;
    }
    int hi = hex_nibble_w(mi_pos[4]);
    int lo = hex_nibble_w(mi_pos[5]);
    if (hi < 0 || lo < 0) return NULL;
    int mi = (hi << 4) | lo;

    const octans_misiom_device_t *model = find_model(vid, pid);
    if (model && out_mi) *out_mi = mi;
    return model;
}

static void write_le32(uint8_t *dst, uint32_t v) {
    dst[0] = (uint8_t)(v & 0xFFu);
    dst[1] = (uint8_t)((v >> 8) & 0xFFu);
    dst[2] = (uint8_t)((v >> 16) & 0xFFu);
    dst[3] = (uint8_t)((v >> 24) & 0xFFu);
}

void octans_misiom_build_request(uint8_t request_code, int is_read, uint8_t out128[128]) {
    if (!out128) return;
    memset(out128, 0, 128u);
    write_le32(out128 + 0, 23u);
    write_le32(out128 + 4, 67u);
    write_le32(out128 + 8, 23u);
    write_le32(out128 + 12, (uint32_t)request_code);
    write_le32(out128 + 24, is_read ? 1u : 0u);
}

int octans_misiom_parse_battery(const uint8_t *buf, size_t len, octans_proto_reading_t *out) {
    if (!buf || len < 2u || !out) return 0;
    if (buf[0] == 0x00u && buf[1] == 0x00u) {
        out->offline = 1;
        out->power_state = OCTANS_PWR_OFFLINE;
        return 1;
    }
    if (buf[0] != 0x87u || buf[1] == 0u || buf[1] > 100u) {
        return 0;
    }
    out->battery_percent = (int8_t)buf[1];
    out->power_state = OCTANS_PWR_DISCHARGING;
    out->valid = 1;
    return 1;
}

static wchar_t ascii_lower_w(wchar_t c) {
    return (c >= L'A' && c <= L'Z') ? (wchar_t)(c + (L'a' - L'A')) : c;
}

static void extract_misiom_instance_key(const wchar_t *path, wchar_t *out, size_t cap) {
    if (!out || cap == 0u) return;
    out[0] = L'\0';
    if (!path || !path[0]) return;

    const wchar_t *h1 = wcschr(path, L'#');
    const wchar_t *h2 = h1 ? wcschr(h1 + 1, L'#') : NULL;
    const wchar_t *h3 = h2 ? wcschr(h2 + 1, L'#') : NULL;
    size_t pos = 0u;
    if (h1 && h2 && h3 && h2 > h1 + 1 && h3 > h2 + 1) {
        const wchar_t *dev_start = h1 + 1;
        size_t dev_len = (size_t)(h2 - dev_start);
        const wchar_t *mi_pos = find_substr_ci_w(dev_start, L"&mi_");
        if (mi_pos && mi_pos < h2) {
            dev_len = (size_t)(mi_pos - dev_start);
        }
        for (size_t i = 0; i < dev_len && pos + 1u < cap; ++i) {
            out[pos++] = ascii_lower_w(dev_start[i]);
        }
        if (pos + 1u < cap) out[pos++] = L'#';
        for (const wchar_t *p = h2 + 1; p < h3 && pos + 1u < cap; ++p) {
            out[pos++] = ascii_lower_w(*p);
        }
        out[pos] = L'\0';
        return;
    }

    for (const wchar_t *p = path; *p && *p != L'{' && pos + 1u < cap; ++p) {
        out[pos++] = ascii_lower_w(*p);
    }
    out[pos] = L'\0';
}

void octans_misiom_format_stable_id(uint16_t vid, uint16_t pid, const wchar_t *path, char *out, size_t cap) {
    if (!out || cap == 0u) return;
    wchar_t key[128];
    extract_misiom_instance_key(path, key, ARRAYSIZE(key));
    if (!key[0]) {
        snprintf(out, cap, "misiom:%04x:%04x", (unsigned)vid, (unsigned)pid);
        return;
    }
    uint32_t hash = 2166136261u;
    for (size_t i = 0; key[i]; ++i) {
        hash ^= (uint32_t)(key[i] & 0xFFu);
        hash *= 16777619u;
        uint32_t hi = ((uint32_t)key[i] >> 8) & 0xFFu;
        if (hi != 0u) {
            hash ^= hi;
            hash *= 16777619u;
        }
    }
    snprintf(out, cap, "misiom:%04x:%04x:%08x", (unsigned)vid, (unsigned)pid, (unsigned)hash);
}

typedef struct misiom_path_entry {
    int score;
    wchar_t path[512];
} misiom_path_entry_t;

typedef struct misiom_group {
    const octans_misiom_device_t *dev;
    wchar_t inst_key[128];
    wchar_t identity_path[512];
    char usb_group[64];
    const octans_hid_info_t *aries;
    misiom_path_entry_t paths[4];
    size_t path_count;
} misiom_group_t;

static void add_group_path(misiom_group_t *g, int score, const wchar_t *path) {
    for (size_t i = 0; i < g->path_count; ++i) {
        if (_wcsicmp(g->paths[i].path, path) == 0) {
            if (score > g->paths[i].score) g->paths[i].score = score;
            return;
        }
    }
    size_t insert_at = g->path_count;
    if (g->path_count < ARRAYSIZE(g->paths)) {
        g->path_count++;
    } else if (score <= g->paths[g->path_count - 1u].score) {
        return;
    } else {
        insert_at = g->path_count - 1u;
    }
    while (insert_at > 0u && score > g->paths[insert_at - 1u].score) {
        g->paths[insert_at] = g->paths[insert_at - 1u];
        --insert_at;
    }
    g->paths[insert_at].score = score;
    wcsncpy(g->paths[insert_at].path, path, ARRAYSIZE(g->paths[insert_at].path) - 1u);
    g->paths[insert_at].path[ARRAYSIZE(g->paths[insert_at].path) - 1u] = L'\0';
}

static void collect_candidates(const GUID *guid,
                               int require_xmosctl,
                               misiom_group_t *groups,
                               size_t *group_count,
                               size_t max_groups) {
    ULONG len_chars = 0;
    if (CM_Get_Device_Interface_List_SizeW(&len_chars, (LPGUID)guid, NULL, CM_GET_DEVICE_INTERFACE_LIST_PRESENT) != CR_SUCCESS ||
        len_chars <= 1u || len_chars > 32768u) {
        return;
    }
    wchar_t *buf = (wchar_t *)calloc(len_chars, sizeof(wchar_t));
    if (!buf) return;

    if (CM_Get_Device_Interface_ListW((LPGUID)guid, NULL, buf, len_chars, CM_GET_DEVICE_INTERFACE_LIST_PRESENT) == CR_SUCCESS) {
        for (const wchar_t *p = buf; *p; p += wcslen(p) + 1u) {
            int mi = -1;
            const octans_misiom_device_t *dev = octans_misiom_match_device_path(p, require_xmosctl, &mi);
            if (!dev) continue;

            wchar_t inst_key[128];
            extract_misiom_instance_key(p, inst_key, ARRAYSIZE(inst_key));
            if (!inst_key[0]) continue;

            char usb_group[64];
            octans_usb_interface_group(p, usb_group);
            size_t slot = *group_count;
            int found = 0;
            for (size_t i = 0; i < *group_count; ++i) {
                if (groups[i].dev == dev && (!wcscmp(groups[i].inst_key, inst_key) ||
                    (usb_group[0] && !strcmp(groups[i].usb_group, usb_group)))) {
                    slot = i;
                    found = 1;
                    break;
                }
            }
            if (!found) {
                if (*group_count >= max_groups) continue;
                slot = (*group_count)++;
                memset(&groups[slot], 0, sizeof(groups[slot]));
                groups[slot].dev = dev;
                wcsncpy(groups[slot].inst_key, inst_key, ARRAYSIZE(groups[slot].inst_key) - 1u);
                groups[slot].inst_key[ARRAYSIZE(groups[slot].inst_key) - 1u] = L'\0';
            }
            if (usb_group[0]) strcpy(groups[slot].usb_group, usb_group);
            if (!groups[slot].identity_path[0])
                wcsncpy(groups[slot].identity_path, p, ARRAYSIZE(groups[slot].identity_path) - 1u);
            int score = (require_xmosctl ? 2 : 0) + ((mi == 0) ? 1 : 0);
            add_group_path(&groups[slot], score, p);
        }
    }
    free(buf);
}

void octans_misiom_init_reading(const octans_misiom_device_t *dev, const wchar_t *path,
                                octans_proto_reading_t *out) {
    if (!dev || !out) return;
    octans_reading_init(out);
    out->vid = dev->vid;
    out->pid = dev->pid;
    out->kind = OCTANS_DEV_HEADSET;
    out->conn = OCTANS_CONN_DONGLE_24G;
    wcsncpy(out->brand, L"Misiom", 31u);
    out->brand[31] = L'\0';
    MultiByteToWideChar(CP_UTF8, 0, dev->name, -1, out->name, 64);
    out->name[63] = L'\0';
    octans_misiom_format_stable_id(dev->vid, dev->pid, path, out->stable_id, sizeof(out->stable_id));
    /* 同型号耳机共存时，模型名称不是实例身份；排程、预筛选和合并共用路径哈希。 */
    out->merge_by_stable_id = 1;
    snprintf(out->source_tag, sizeof(out->source_tag), "misiom_xmosctl");
}

static int query_misiom_path(const wchar_t *path, octans_proto_reading_t *out) {
    if (octans_hid_paused()) return 0;
    HANDLE h = CreateFileW(
        path,
        GENERIC_READ | GENERIC_WRITE,
        FILE_SHARE_READ | FILE_SHARE_WRITE,
        NULL,
        OPEN_EXISTING,
        0,
        NULL
    );
    if (h == INVALID_HANDLE_VALUE) return 0;

    uint8_t req[128];
    uint8_t resp[128];
    octans_misiom_build_request(0x87u, 1, req);

    int ok = 0;
    for (int attempt = 0; attempt < 2 && !octans_hid_paused(); ++attempt) {
        memset(resp, 0, sizeof(resp));
        DWORD returned = 0;
        if (!DeviceIoControl(h, OCTANS_MISIOM_IOCTL, req, sizeof(req), resp, sizeof(resp), &returned, NULL)) {
            DWORD err = GetLastError();
            /* ERROR_INVALID_FUNCTION (1) means firmware explicitly does not support 0x87 battery query */
            if (err == ERROR_INVALID_FUNCTION) break;
            if (attempt == 0) { Sleep(40); continue; }
            break;
        }

        size_t len = octans_misiom_reply_size(resp, returned);
        if (octans_misiom_parse_battery(resp, len, out)) {
            ok = 1;
            break;
        }
        if (len >= 2u && resp[0] == 0x87u && resp[1] == 0x00u && attempt == 0) {
            /* Brief not-ready state reported by headset firmware right after wake/attach */
            Sleep(60);
            continue;
        }
        break;
    }

    CloseHandle(h);
    return ok;
}

int octans_misiom_aries_iface(const octans_hid_info_t *info) {
    return info && info->vid == 0x39A5 && info->pid == 0x3D21 && !info->is_bluetooth &&
           !info->is_system_exclusive && !info->open_error && info->path[0] &&
           info->usage_page == 0xFF90 && info->usage == 1 &&
           info->input_len == 64 && info->output_len == 64;
}

int octans_misiom_parse_aries(const uint8_t *buf, size_t len, octans_proto_reading_t *out) {
    if (!buf || !out || len != 64 || buf[0] != 0x55 || buf[1] != 0x70 ||
        buf[2] > 100) return 0;
    out->battery_percent = (int8_t)buf[2];
    out->power_state = OCTANS_PWR_DISCHARGING;
    out->valid = 1;
    strcpy(out->source_tag, "misiom_aries");
    return 1;
}

static int query_aries(const octans_hid_info_t *info, octans_proto_reading_t *out) {
    octans_hid_dev_t device;
    if (octans_hid_paused() || octans_hid_open(info->path, 1, 1, &device) < 0) return 0;
    const uint8_t request[64] = {0x55, 0x70};
    int valid = 0;
    if (device.can_read && device.input_len == 64 && device.output_len == 64 &&
        !octans_hid_write_output_intr_only(&device, request, sizeof(request))) {
        ULONGLONG deadline = GetTickCount64() + 1500;
        while (!octans_hid_paused()) {
            ULONGLONG now = GetTickCount64();
            if (now >= deadline) break;
            uint8_t reply[64];
            int length = octans_hid_read_input(&device, reply, sizeof(reply), (uint32_t)(deadline - now));
            if (length <= 0) break;
            if (octans_misiom_parse_aries(reply, (size_t)length, out)) {
                valid = 1;
                break;
            }
        }
    }
    octans_hid_close(&device);
    return valid;
}

static int has_standard_features(const octans_hid_info_t *info) {
    return info->feature_len && info->num_feature_value_caps && !info->is_system_exclusive &&
           !info->open_error && !info->is_bluetooth;
}

static int query_standard(const octans_hid_info_t *info, octans_proto_reading_t *out) {
    octans_hid_dev_t device;
    if (octans_hid_paused() || octans_hid_open(info->path, 0, 0, &device) < 0) return 0;
    int percent = -1, signal = -1;
    int status = octans_hid_read_std_battery(&device, &percent, &signal, NULL, NULL);
    octans_hid_close(&device);
    if (status || percent < 0 || percent > 100) return 0;
    out->battery_percent = (int8_t)percent;
    out->signal_percent = (int8_t)signal;
    out->power_state = OCTANS_PWR_DISCHARGING;
    out->valid = 1;
    strcpy(out->source_tag, "misiom_std");
    return 1;
}

static misiom_group_t *attach_hid(misiom_group_t *groups, size_t *count, size_t capacity,
                                   const octans_hid_info_t *info) {
    const octans_misiom_device_t *model = find_model(info->vid, info->pid);
    if (!model || info->is_bluetooth || !strchr(info->group_key, '@')) return NULL;
    int unresolved = 0;
    for (size_t index = 0; index < *count; ++index) {
        misiom_group_t *group = &groups[index];
        if (group->dev != model) continue;
        if (!strcmp(group->usb_group, info->group_key)) return group;
        if (!group->usb_group[0]) unresolved = 1;
    }
    if (unresolved || *count >= capacity ||
        (!octans_misiom_aries_iface(info) && !has_standard_features(info))) return NULL;
    misiom_group_t *group = &groups[(*count)++];
    memset(group, 0, sizeof(*group));
    group->dev = model;
    wcsncpy(group->identity_path, info->path, ARRAYSIZE(group->identity_path) - 1u);
    strcpy(group->usb_group, info->group_key);
    return group;
}

size_t octans_misiom_poll_all(const octans_merge_state_t *schedule, const octans_hid_info_t *ifaces,
                              size_t iface_count, int *group_hit, octans_proto_reading_t *out,
                              size_t max_out, octans_select_fn selected, void *ctx) {
    if (!out || !max_out || iface_count > OCTANS_MAX_HID_IFACES || (iface_count && !ifaces)) return 0;
    misiom_group_t groups[16];
    size_t group_count = 0;
    collect_candidates(&kMisiomAudioInterfaceGuid, 1, groups, &group_count, ARRAYSIZE(groups));
    collect_candidates(&kMisiomDeviceControlGuid, 0, groups, &group_count, ARRAYSIZE(groups));

    misiom_group_t *owners[OCTANS_MAX_HID_IFACES] = {0};
    for (size_t pos = 0; pos < iface_count; ++pos) {
        const octans_hid_info_t *info = &ifaces[pos];
        if (group_hit && group_hit[pos]) continue;
        misiom_group_t *group = attach_hid(groups, &group_count, ARRAYSIZE(groups), info);
        if (!group) continue;
        owners[pos] = group;
        if (group_hit) group_hit[pos] = 1;
        if (octans_misiom_aries_iface(info)) group->aries = info;
    }

    size_t count = 0;
    for (size_t index = 0; index < group_count && count < max_out && !octans_hid_paused(); ++index) {
        const misiom_group_t *group = &groups[index];
        octans_proto_reading_t reading;
        if (!group->identity_path[0]) continue;
        octans_misiom_init_reading(group->dev, group->identity_path, &reading);
        if (octans_merge_deferred(schedule, reading.stable_id, 0)) continue;
        char id[64];
        octans_merge_key(&reading, id, sizeof(id));
        if (selected && !selected(ctx, id)) continue;

        int found = group->aries && query_aries(group->aries, &reading);
        for (size_t path = 0; !found && path < group->path_count; ++path)
            found = query_misiom_path(group->paths[path].path, &reading);
        for (size_t pos = 0; !found && pos < iface_count; ++pos)
            if (owners[pos] == group && has_standard_features(&ifaces[pos]))
                found = query_standard(&ifaces[pos], &reading);
        if (found) {
            strcpy(reading.poll_group, reading.stable_id);
            out[count++] = reading;
        }
    }
    return count;
}
