#include "ui_alert.h"
#include <stdio.h>

using octans_ui::AlertDelivery;

static int checks;
#define CHECK(x) do { ++checks; if (!(x)) { fprintf(stderr, "低电量通知：%s\n", #x); return 1; } } while (0)

int main() {
    AlertDelivery batch[3] = {};
    for (auto &device : batch) CHECK(device.Ready(0));
    // 名称只能容纳两项；Shell 接受请求并不代表已经展示。
    for (int i = 0; i < 2; ++i) batch[i].Submit(51, 10);
    CHECK(!batch[0].alerted);
    CHECK(!batch[0].Ready(60009));
    CHECK(batch[2].Ready(11));
    for (auto &device : batch) device.Displayed(51);
    CHECK(batch[0].alerted && batch[1].alerted);
    CHECK(!batch[2].alerted);
    CHECK(!batch[0].Ready(999999));
    // 请求尚未展示时恢复充电，会取消旧请求；即使设备位置被复用也一样。
    batch[1] = {};
    batch[1].Displayed(51);
    CHECK(batch[1].Ready(100));
    batch[1].Submit(52, 100);
    batch[1].Displayed(51);
    CHECK(!batch[1].alerted);
    batch[1].Displayed(52);
    CHECK(batch[1].alerted);
    // Shell 静默拒绝、超时或处于免打扰时段时，仅重试两次，然后等待状态重置。
    batch[2].Submit(53, 0);
    CHECK(batch[2].Ready(60000));
    batch[2].Submit(54, 60000);
    CHECK(batch[2].Ready(120000));
    batch[2].Submit(55, 120000);
    CHECK(!batch[2].Ready(999999));
    batch[2] = {};
    CHECK(batch[2].Ready(0));
    printf("低电量通知：%d 项检查通过\n", checks);
    return 0;
}
