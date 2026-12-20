# ATK 鼠标型号读取原理

## 1. 核心结论

ATK 鼠标的真实型号不能只根据 USB 接收器名称判断。正确流程是：

1. 枚举 ATK 的 HID 接口。
2. 根据接口的 VID、PID、Usage Page、Usage、输入长度和输出长度选择协议。
3. 向厂商协议接口发送型号查询指令。
4. 读取回包中的 `CID` 和 `MID`。
5. 根据协议族使用对应的型号表进行映射。
6. 将映射结果覆盖接收器显示的通用名称。

接收器接口名可能统一显示成类似下面的名称：

```text
Wireless mouse 8k dongle-M1
ATK 8K M1
```

这些名称通常只代表接收器接口，不能直接代表当前配对的鼠标型号。

## 2. 为什么必须区分协议族

`CID/MID` 不是 ATK 全部产品共用的一张全局表。相同的编号在不同协议方案中可能代表不同型号。

| 协议族 | 典型接口 | 17 / 64 字节报告 | `CID=1、MID=21` |
|---|---|---|---|
| Compx | `FF02` 或 `FF04` | 17 字节 | `ATK A9 Air` |
| Nordic / Bitmouse | `FF05:0001` | 64 字节 | `ATK PHANTOM ULTIMATE` |

当前 PHANTOM 接收器的实机接口是：

```text
VID/PID  373B:12F5
接口     MI=03
Usage    FF05:0001
输入长度 64 字节
输出长度 64 字节
```

因此它必须使用 Nordic 专用映射。直接使用 Compx 表会把 PHANTOM 错误显示成 A9 Air。

## 3. Compx 型号查询

### 3.1 适用接口

Compx 型号查询用于 17 字节厂商报告接口。典型接口特征如下：

```text
Usage Page  FF02 或 FF04
报告长度   17 字节
传输方式   Output Report 或 Output Interrupt
```

### 3.2 请求帧

请求帧由 `octans_atk_build_compx_model()` 生成，长度为 17 字节。

初始内容全部为零，然后设置：

```text
字节 [0]   0x08
字节 [1]   0x10
字节 [2..15] 0x00
字节 [16]  校验和
```

校验和计算方式如下：

```text
checksum = 0x55 - sum(frame[0..15])
```

计算结果保留低 8 位。标准请求的校验和为 `0x3D`。

### 3.3 回包解析

有效回包需要满足以下条件：

- 长度为 17 字节。
- 报告类型为 `0x08` 或兼容的 `0x09`。
- 命令字节为 `0x10`。
- 第 16 字节校验和正确。

字段位置如下：

| 字节 | 含义 |
|---:|---|
| `[6]` | `CID` |
| `[7]` | `MID` |
| `[16]` | 校验和 |

解析出编号后，使用 Compx 型号表进行映射。例如：

```text
CID=1、MID=80 → ATK ARC 01 ULTIMATE+
CID=1、MID=90 → ATK F1 V3 PIKACHU Edition
CID=1、MID=21 → ATK A9 Air
```

## 4. Nordic / FF05 型号查询

### 4.1 适用接口

Nordic 型号查询用于 ATK 的 64 字节接收器接口。典型接口特征如下：

```text
Usage Page  FF05
Usage       0001
输入长度    64 字节
输出长度    64 字节
报告 ID     0x08
```

当前 PHANTOM 接收器 `373B:12F5` 的 `MI=03` 接口属于这一类。

### 4.2 请求帧

请求帧由 `octans_atk_build_nordic_model()` 生成，长度为 64 字节。

| 字节 | 值 | 含义 |
|---:|---:|---|
| `[0]` | `0x08` | 报告 ID |
| `[1]` | 动态计算 | 校验和 |
| `[2]` | `0x72` | Nordic 协议标识 |
| `[3]` | `0x08` | 数据类型 |
| `[4]` | `0x00` | 命令序列号 |
| `[5]` | `0x01` | 接收器 / 无线鼠标方向 |
| `[6]` | `0x4A` | 获取鼠标型号命令 |
| `[7]` | `0x06` | 有效数据长度 |

校验和计算方式如下：

```text
checksum = sum(frame[2..63])
```

计算结果保留低 8 位并写入 `[1]`。标准请求的校验和为 `0xCB`。

### 4.3 回包解析

有些 Windows HID 路径会在报告前增加一个 `0x00`，因此解析时会兼容性去除这个前缀。

有效回包需要满足：

- `[0] = 0x08`
- `[1] = 0x72`
- `[2] = 0x00`，返回成功
- `[5] = 0x4A`
- `[6] = 0x06`
- `[7] = 0x00`

型号字段的位置如下：

| 字节 | 含义 |
|---:|---|
| `[8]` | `CID` |
| `[9..12]` | 小端序 `MID` |

小端序计算方式如下：

```text
MID = data[9]
    | (data[10] << 8)
    | (data[11] << 16)
    | (data[12] << 24)
```

### 4.4 实机回包示例

当前 PHANTOM 接收器实机返回过下面的回包：

```text
08 72 00 08 00 4A 06 00 01 15 00 00 00 00 00 00 ...
```

解析结果为：

```text
CID = 1
MID = 21
```

由于这个回包来自 `FF05` Nordic 接口，所以使用 Nordic 型号表：

```text
CID=1、MID=21 → ATK PHANTOM ULTIMATE
```

## 5. 型号表的选择规则

项目中使用两套独立查询函数：

```c
octans_atk_model_lookup()
```

用于 Compx 协议，包含 167 项官方 COMPX 映射。

```c
octans_atk_nordic_model_lookup()
```

用于 Nordic / `FF05` 协议，包含 87 项官方 BITMOUSE 映射。

Nordic 查询不会回退到 Compx 表。未知编号保留接收器原名，避免把无法确认的型号猜测成其他产品。

| CID | MID | Compx 显示型号 | Nordic 显示型号 |
|---:|---:|---|---|
| 1 | 1 | 未定义 | ATK ZERO |
| 1 | 10 | ATK X1 Ultimate 2.0 | ATK PHANTOM ULTIMATE |
| 1 | 21 | ATK A9 Air | ATK PHANTOM ULTIMATE |
| 1 | 26 | ATK ZERO | ATK A9 Air |
| 1 | 36 | 未定义 | ATK PHANTOM ULTIMATE |
| 2 | 2 | ATK Dragonfly F1 PRO | ATK A9 SE NK |

## 6. Octans 中的实际读取流程

完整读取流程位于：

```text
engine/family_request.c
```

执行顺序如下：

1. 通过协议表匹配 HID 接口。
2. 判断接口是否属于 `VAR_ATK_COMPX_8K` 或 `VAR_ATK_PHANTOM_8K`。
3. 清空旧输入报告。
4. 发送型号查询请求。
5. 在限定次数和超时时间内读取输入报告。
6. 校验报告类型、命令字节、长度、返回状态和字段位置。
7. 调用对应协议族的型号映射函数。
8. 将品牌和真实型号写入设备结果。
9. 继续执行原有电量、充电和休眠查询。

`373B:1155` L1 共用接口只发送一次 `0x4A` 型号查询。已确认 `CID=1、MID=1` 时显示 `ATK ZERO` 并沿用原有充电查询条件；其他配对或查询失败时保留原接收器名称和只读电量查询。

## 7. 显示型号与物理实例身份

显示型号和物理实例身份是两个不同概念：

- 显示型号来自当前配对鼠标的 `CID/MID`。
- 实例身份来自 HID 接口的物理分组 `group_key`，包含 USB 父设备信息。

稳定 ID 格式为：

```text
atk:<group_key 的 64 位 FNV-1a 哈希>
```

例如：

```text
atk:6f4b2a8c19d307e5
```

稳定 ID 不包含 `CID/MID`，因此型号查询成功、超时或返回未知编号时，同一接收器始终使用同一身份。两只同型号接收器具有不同的物理分组，因此仍显示为两张独立卡片，不会因型号相同而合并。

## 8. 型号查询和电量查询的关系

型号查询与电量查询是两个独立步骤。

Nordic 设备的基本电量读取仍然使用电量命令：

```text
0x07  查询电量
0x0F  查询充电状态
```

型号查询使用：

```text
0x4A  查询 CID/MID
```

因此型号读取失败时，不会直接判定电量协议失败。反过来，型号识别成功也不能保证设备一定返回有效电量；设备休眠、断线或固件无响应时仍按原有策略处理。

## 9. 回归验证

独立测试位于：

```text
tests/test_atk_model.cpp
```

覆盖内容包括：

- Compx 请求字段、CRC 和回包解析。
- Nordic 请求字段、校验和、前导零兼容和回包解析。
- 错误状态、错误命令和截断回包拒绝。
- Compx 与 Nordic 同名编号的映射差异。
- 未知 Nordic 编号不能回退到 Compx 表。
- 同型号 Compx 和 Nordic 多接收器实例隔离。
- 型号查询成功与失败时的稳定 ID 一致性。
- 长物理路径生成固定长度且不重复的身份。
- 查询结果与真实设备合并逻辑的集成。

正式构建会编译并运行该测试：

```powershell
.\build.ps1
```

成功时输出：

```text
ATK 型号读取检查通过，共 76 项
```

## 10. 调试方法

在项目目录执行：

```powershell
.\build\octans-cli.exe list --json --debug
```

重点查看原始 HID 报告，并同时记录：

- VID/PID
- 接口编号 `MI`
- Usage Page 和 Usage
- 输入、输出报告长度
- 原始型号回包
- 解析出的 `CID/MID`
- 最终映射到的型号名称
- 物理分组生成的稳定 ID

只记录 `CID/MID` 而不记录接口协议，无法判断应该使用哪一套官方型号表。

## 11. 相关代码文件

- `engine/atk_model.h`
- `engine/atk_model.c`
- `engine/family_request.c`
- `tests/test_atk_model.cpp`
