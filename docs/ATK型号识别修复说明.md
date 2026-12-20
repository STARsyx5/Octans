# ATK 型号识别修复说明

## 问题现象

ATK PHANTOM ULTIMATE 的接收器返回 `CID=1、MID=21` 时，如果错误地使用 Compx 映射，界面会显示成 `ATK A9 Air`。

实机接收器信息如下：

- VID/PID：`373B:12F5`
- 接口：`MI=03`、`FF05:0001`
- 型号查询回包：`08 72 00 08 00 4A 06 00 01 15 00 00 00 ...`
- 解析结果：`CID=1`、`MID=21`

## 根因

ATK 的 `CID/MID` 不是跨所有协议族共用的一张表。同一个编号在不同方案中可能对应不同型号：

```text
Compx：CID=1、MID=21 → ATK A9 Air
Nordic/FF05：CID=1、MID=21 → ATK PHANTOM ULTIMATE
```

此前实现将 Compx 表直接用于 Nordic 接收器，导致真实回包被套用错误映射。

另一个身份问题是仅按 `atk:<CID>:<MID>` 生成稳定 ID。这样两只同型号接收器会合并成一张卡片，而且型号查询偶发失败时，成功与失败样本可能使用不同身份，造成卡片闪断或重复。

## 修复内容

- 保留 Compx 协议原有 167 项映射，避免真正的 Compx A9 Air 被改名。
- 新增 Nordic 专用 87 项 BITMOUSE 映射。
- Nordic 查询只使用自身型号表，不再回退到 Compx 表。
- 未知编号保留接收器原名，不强行猜测。
- 增加严格的 Compx CRC 校验和 Nordic 返回状态、命令、长度校验。
- 兼容 Windows HID 路径可能增加的单个前导零。
- ATK 稳定 ID 改为物理 `group_key` 的 64 位 FNV-1a 哈希，不再包含型号编号。
- 两只同型号接收器保持独立卡片；型号查询成功、超时或未知结果均复用同一身份。
- 合并 L1 共用接口的重复 `0x4A` 查询，只发送一次并保留原有电量、充电行为。
- 新增独立协议、映射、长路径身份和真实设备合并回归测试。

## 映射示例

| CID | MID | Compx | Nordic |
|---:|---:|---|---|
| 1 | 1 | 未定义 | ATK ZERO |
| 1 | 10 | ATK X1 Ultimate 2.0 | ATK PHANTOM ULTIMATE |
| 1 | 21 | ATK A9 Air | ATK PHANTOM ULTIMATE |
| 1 | 26 | ATK ZERO | ATK A9 Air |
| 1 | 36 | 未定义 | ATK PHANTOM ULTIMATE |
| 2 | 2 | ATK Dragonfly F1 PRO | ATK A9 SE NK |

## 验证范围

`tests/test_atk_model.cpp` 共 76 项检查，覆盖：

- 两套请求帧和响应解析。
- 损坏 CRC、错误状态、错误命令和截断长度。
- 相同编号在两套协议下的不同名称。
- 未知 Nordic 编号不能套用 Compx 表。
- 两只同型号 Compx / Nordic 接收器的实例隔离。
- 型号查询成功与失败时身份一致。
- 长物理路径的固定长度身份。
- 合并结果保持多张设备卡片。

完整构建会运行该测试以及上游原有协议、设备扫描、引擎和更新器回归。

## 影响范围

本次改动只影响 ATK 真实型号读取与实例身份，不改变其他品牌协议，也不携带觅声、任务栏、Luna、通知或活动设备等功能。

Nordic 电量、充电和休眠处理仍沿用原有流程；Compx 电量查询与型号查询相互独立，型号识别失败时继续读取电量。

## 相关代码

- `engine/atk_model.h`
- `engine/atk_model.c`
- `engine/family_request.c`
- `tests/test_atk_model.cpp`
- `docs/ATK鼠标型号读取原理.md`
