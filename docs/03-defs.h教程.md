# 03 — defs.h 教程（全局常量与类型定义）

## 这个文件是干什么的？

`defs.h` 是整个项目的**"字典"**。它定义了所有模块共用的常量和数据类型。

**核心设计思想：** 把"魔法数字"变成有名字的常量。比如 `0x02` 不知所云，但 `OC_WRITE_REGS`（写寄存器操作码）一看就懂。

---

## 防止重复包含

```cpp
#ifndef DEFS_H
#define DEFS_H
// ... 内容 ...
#endif // DEFS_H
```

**Include Guard（包含保护）**。防止同一个 .h 被多次 `#include`：

1. 第一次包含 → `DEFS_H` 未定义 → `#ifndef` 为真 → 定义 `DEFS_H`，处理内容
2. 第二次包含 → `DEFS_H` 已定义 → `#ifndef` 为假 → 跳过全部内容

---

## `#include <QtGlobal>`

提供 Qt 的跨平台基本类型：

| Qt 类型 | 对应 C++ 类型 | 说明 |
|---------|--------------|------|
| `quint8` | `uint8_t` | 无符号 8 位 (0~255) |
| `quint16` | `uint16_t` | 无符号 16 位 (0~65535) |
| `quint32` | `uint32_t` | 无符号 32 位 (0~42亿) |

**为什么不用 C++ 原生类型？** 跨平台保证。不同平台上 `int` 可能是 16/32 位，但 `quint32` 永远是 32 位。

---

## constexpr 常量

```cpp
constexpr int REG_COUNT = 71;    // 寄存器数量
constexpr int VM_COUNT  = 16;    // VM参数数量 (4x4矩阵)
```

### constexpr vs const

| 特性 | `const` | `constexpr` |
|------|---------|-------------|
| 值在编译期确定？ | 不一定 | **一定** |
| 可以定义数组大小？ | 不一定 | **可以** |
| 可以用作 switch case？ | 不一定 | **可以** |

`constexpr` 确保 `REG_COUNT` 在编译期就是 71，可以直接用来声明数组：
```cpp
quint32 regs[REG_COUNT];  // OK！编译期就知道大小是71
```

### 为什么是 71 个寄存器？

芯片寄存器地址**不连续**：
```
RDD     (0xDD)  →  1 个   — 复位/设备ID
R20~R2F         → 16 个   — 偏置（放大链路直流偏置）
R30~R3F         → 16 个   — 配置（功能控制）
R50~R5F         → 16 个   — ADC / 校准
R60~R65         →  6 个   — 控制
R70~R7F         → 16 个   — 另一组配置

总计: 1 + 16 + 16 + 16 + 6 + 16 = 71
```

### 为什么是 16 个 VM？

VM（Vector Modulator，向量调制器）按 4×4 矩阵排列：4行 × 4列 = 16。

---

## 帧格式常量

```cpp
constexpr int FRAME_HEADER_SIZE = 24;   // 帧头
constexpr int FRAME_DATA_SIZE   = 328;  // 数据区
constexpr int FRAME_TAIL_SIZE   = 4;    // 帧尾
constexpr int FRAME_TOTAL_SIZE  = 352;  // 总长
```

帧结构图：
```
偏移 0~23        偏移 24~351     偏移 348~351
┌──────────────┬────────────────┬──────────┐
│  24字节帧头   │  328字节数据区  │ 4字节帧尾 │
│ 同步码+控制信息│ 71×4=284+填充44│ 7E 7E 7E 7E│
└──────────────┴────────────────┴──────────┘
         总计 352 字节
```

这些数值来自硬件协议文档，上位机和 FPGA 必须约定一致的帧格式。

---

## OC 操作码

```cpp
constexpr quint8 OC_WRITE_REGS    = 0x02;  // 写所有芯片统一寄存器
constexpr quint8 OC_READ_REGS     = 0x09;  // 读寄存器回读
constexpr quint8 OC_WRITE_VM_ALL  = 0x03;  // 写所有芯片VM参数
constexpr quint8 OC_WRITE_VM_CHIP = 0x08;  // 写指定芯片VM
constexpr quint8 OC_READ_VM       = 0x07;  // 读VM回读
constexpr quint8 OC_READ_OC12     = 0x0C;  // 读OC12测试数据
```

OC = Operation Code（操作码）。每个操作码告诉 FPGA "这次通信要做什么"。

**重要：不是所有时序模式都支持所有 OC！** 比如：
- E48 模式1：只支持 OC2
- E48 模式2：支持 OC2 + OC3
- E48 模式3：支持全部 OC

这个对应关系在 mainwindow.cpp 的 `s_modes[]` 中定义。

---

## 时序模式

```cpp
constexpr quint8 E62_MODE1 = 0x00;
constexpr quint8 E62_MODE2 = 0x10;
constexpr quint8 E48_MODE1 = 0x01;
constexpr quint8 E48_MODE2 = 0x11;  // 默认常用
constexpr quint8 E48_MODE3 = 0x21;
```

E62 和 E48 是两种芯片型号的时序方案。不同模式对应不同的时钟频率和触发方式。

---

## VmParams 结构体

```cpp
struct VmParams {
    quint8  a0          = 255;   // 幅度衰减
    int     theta_x     = 0;     // X方向相位
    int     theta_y     = 0;     // Y方向相位
    int     delta_theta = 0;     // 相位增量
    quint8  ampa        = 255;   // 放大器增益
    quint16 i_val       = 256;   // I路（同相）幅值
    quint16 q_val       = 256;   // Q路（正交）幅值
};
```

**C++11 类内初始值** — 定义时直接给成员赋默认值：
```cpp
VmParams vm;      // a0=255, theta_x=0, ..., i_val=256, q_val=256
vm.i_val = 512;   // 只改需要的
```

不用写构造函数，也不用担心忘记初始化。

---

## 与后续版本的差异

V1.0 的 defs.h **没有** `REG_DEFAULTS` 默认寄存器值数组。默认值在 mainwindow 的寄存器编辑框中固定为 `"00000000"`，不支持一键复位到出厂默认值。
