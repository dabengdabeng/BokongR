# 04 — frame.h / frame.cpp 教程（帧协议层）

## 这个模块是干什么的？

`Frame` 命名空间负责**把数据打包成帧**（发送用）和**从帧中解析数据**（接收用）。

上位机和 FPGA 之间通过网口传输的是**字节流**。双方必须约定一个"协议"——即字节流中每个字节是什么意思。这个模块就是协议的实现。

---

## 核心概念：帧结构

一个完整帧 = 352 字节，分为三部分：

```
偏移量    大小      内容
─────────────────────────────────
0         4字节     同步头 55 AA AA 55（固定，标识帧开始）
4         4字节     总包数 totalPackets
8         4字节     当前包序号 packetIdx
12        4字节     芯片X坐标 chipX
16        4字节     芯片Y坐标 chipY
18        1字节     时序模式 timingMode
19        1字节     操作码 ocCode
20        4字节     保留（填0）
────────── 以上是24字节帧头 ──────────
24        284字节   71个寄存器值 (71 × 4字节)
308       44字节    填充0（凑到328字节数据区）
────────── 以上是328字节数据区 ────────
348       4字节     帧尾 7E 7E 7E 7E（固定，标识帧结束）
────────── 以上是4字节帧尾 ──────────
总计：352字节
```

---

## namespace Frame（命名空间）

```cpp
namespace Frame {
    // ... 一堆函数 ...
} // namespace Frame
```

**命名空间**就像文件夹，把相关函数组织在一起，避免名字冲突。

调用时要加前缀：`Frame::buildFrame(...)`、`Frame::checkHeader(...)`。

相比创建一个类，命名空间更轻量——不需要创建对象，直接调用函数。

---

## 头文件 (frame.h) 详解

### 前向声明

```cpp
struct RegReadResult;
struct VmReadResult;
```

告诉编译器"这两个结构体存在，但定义在后面"。这样后面的函数声明就可以用这些类型了。

### 构建帧的函数

```cpp
QByteArray buildFrame(quint8 ocCode, quint8 timingMode,
                      int numLine, int numCol,
                      int chipX, int chipY,
                      int packetIdx, int totalPackets,
                      const quint32 regs[REG_COUNT]);
```

**参数说明：**
| 参数 | 类型 | 含义 |
|------|------|------|
| `ocCode` | quint8 | 操作码（0x02写寄存器、0x09读寄存器等） |
| `timingMode` | quint8 | 时序模式 |
| `numLine` | int | 阵列行数 |
| `numCol` | int | 阵列列数 |
| `chipX/Y` | int | 目标芯片坐标 |
| `packetIdx` | int | 当前第几包（从0开始） |
| `totalPackets` | int | 一共几包 |
| `regs` | quint32[] | 71个寄存器的值 |

**返回值：** `QByteArray` — Qt 的字节数组，包含完整的352字节帧。

```cpp
QByteArray buildVmFrame(quint8 ocCode, quint8 timingMode,
                        int numLine, int numCol,
                        int chipX, int chipY,
                        int packetIdx, int totalPackets,
                        const VmParams vms[VM_COUNT]);
```

和 `buildFrame` 类似，但专门处理 VM 参数。它先把 VmParams 转换成寄存器格式，再调用 `buildFrame`。

### 解析帧的函数

```cpp
bool checkHeader(const QByteArray& data);  // 检查是不是合法帧（同步头对不对）
int getChipX(const QByteArray& data);      // 从帧中读芯片X坐标
int getChipY(const QByteArray& data);      // 从帧中读芯片Y坐标
quint8 getOcCode(const QByteArray& data);  // 从帧中读操作码
```

### 解析结果结构体

```cpp
struct RegReadResult {
    bool valid = false;       // 解析是否成功
    int chipX = 0, chipY = 0;// 哪颗芯片
    quint32 regs[REG_COUNT] = {}; // 71个寄存器值
};
```

用结构体把多个返回值打包在一起。`valid = false` 表示数据不合法（比如帧太短、同步头不对）。

---

## 实现文件 (frame.cpp) 详解

### 字节序工具函数

```cpp
static void writeU32(quint8* p, quint32 v)
{
    p[0] = (v >> 24) & 0xFF;  // 最高字节
    p[1] = (v >> 16) & 0xFF;
    p[2] = (v >>  8) & 0xFF;
    p[3] =  v        & 0xFF;  // 最低字节
}

static quint32 readU32(const quint8* p)
{
    return (quint32(p[0]) << 24) | (quint32(p[1]) << 16)
         | (quint32(p[2]) <<  8) |  quint32(p[3]);
}
```

**`static` 关键字** — 在 .cpp 文件中，`static` 表示"这个函数只在当前文件可见"。其他 .cpp 文件不能调用它。这是"内部链接"，相当于"私有辅助函数"。

**大端序（Big-Endian）**：最高字节放在最低地址。比如数值 `0x12345678`：
```
地址:   p[0]  p[1]  p[2]  p[3]
内容:   0x12  0x34  0x56  0x78
```

FPGA 协议规定用大端序，所以我们必须按大端序写入/读出。

**位操作解读：**
```cpp
(v >> 24) & 0xFF   // 右移24位，取最高字节
(v >> 16) & 0xFF   // 右移16位，取次高字节
```

### 寄存器索引到地址的映射

```cpp
static int regAddr(int index)
{
    if (index == 0)           return 0xDD;
    if (index >= 1  && index <= 16) return 0x20 + (index - 1);
    // ...
}
```

索引 0 对应地址 0xDD，索引 1 对应 0x20，索引 2 对应 0x21... 因为芯片寄存器地址不连续，需要一个映射函数。

### buildFrame — 构建完整帧（核心函数）

```cpp
QByteArray buildFrame(...)
{
    // 第1步：创建352字节的全0数组
    QByteArray frame(FRAME_TOTAL_SIZE, 0);
    auto* p = reinterpret_cast<quint8*>(frame.data());
```

**`QByteArray(size, ch)`** — 创建指定大小的字节数组，每个字节初始化为 ch。

**`frame.data()`** — 返回指向内部数据的 `char*` 指针。

**`reinterpret_cast<quint8*>`** — 把 `char*` 转成 `unsigned char*`。因为我们要按无符号字节处理。

```cpp
    // 第2步：填充帧头
    p[0] = 0x55; p[1] = 0xAA; p[2] = 0xAA; p[3] = 0x55;
    writeU32(p + 4,  quint32(totalPackets));
    writeU32(p + 8,  quint32(packetIdx));
    writeU32(p + 12, quint32(chipX));
    writeU32(p + 16, quint32(chipY));
    p[18] = timingMode;
    p[19] = ocCode;
```

按协议规定，逐字节写入帧头的每个字段。

```cpp
    // 第3步：填充数据区
    for (int i = 0; i < REG_COUNT && i * 4 + 4 <= FRAME_DATA_SIZE; ++i) {
        writeU32(p + FRAME_HEADER_SIZE + i * 4, regs[i]);
    }
```

71个寄存器，每个4字节，从偏移24开始依次写入。

```cpp
    // 第4步：填充帧尾
    int tailOff = FRAME_HEADER_SIZE + FRAME_DATA_SIZE;
    p[tailOff]     = 0x7E;
    p[tailOff + 1] = 0x7E;
    p[tailOff + 2] = 0x7E;
    p[tailOff + 3] = 0x7E;

    return frame;
}
```

### buildVmFrame — VM 参数打包

```cpp
QByteArray buildVmFrame(...)
{
    quint32 regs[REG_COUNT] = {};
    for (int i = 0; i < VM_COUNT; ++i) {
        regs[i * 2]     = quint32(vms[i].i_val);
        regs[i * 2 + 1] = quint32(vms[i].q_val);
    }
    return buildFrame(ocCode, timingMode, ...);
}
```

巧妙之处：**复用 `buildFrame`**。先把 VM 的 I/Q 值塞进"寄存器数组"的格式，然后直接调用 `buildFrame`。代码不重复。

### checkHeader — 校验帧头

```cpp
bool checkHeader(const QByteArray& data)
{
    if (data.size() < FRAME_HEADER_SIZE) return false;
    auto* p = reinterpret_cast<const quint8*>(data.constData());
    return p[0] == 0x55 && p[1] == 0xAA && p[2] == 0xAA && p[3] == 0x55;
}
```

**`constData()`** — 返回 `const char*`，用于只读访问。比 `data()` 更安全（不会触发深拷贝）。

### parseRegRead — 解析寄存器读取响应

```cpp
RegReadResult parseRegRead(const QByteArray& data)
{
    RegReadResult r;
    if (data.size() < FRAME_HEADER_SIZE + REG_COUNT * 4) return r;
    //       ↑ 数据不够长就返回 valid=false

    auto* p = reinterpret_cast<const quint8*>(data.constData());
    r.chipX = int(readU32(p + 12));
    r.chipY = int(readU32(p + 16));
    for (int i = 0; i < REG_COUNT; ++i)
        r.regs[i] = readU32(p + FRAME_HEADER_SIZE + i * 4);
    r.valid = true;
    return r;
}
```

**返回值优化 (RVO)**：函数返回结构体时，现代编译器会直接在调用者的栈上构造对象，不会产生拷贝开销。所以返回 `RegReadResult`（包含71个 quint32 的数组）是高效的。

---

## 设计思路总结

```
           buildFrame()          QTcpSocket::write()
  寄存器值 ──────────→ 字节数组 ──────────────────→ 网络发送
                                                            ↓
  界面显示 ←── parseRegRead() ←── 字节数组 ←── QTcpSocket::readAll()
```

- **打包**（build）：把结构化数据转成字节流
- **解析**（parse）：把字节流转回结构化数据
- 协议层不关心数据从哪来、到哪去，只负责格式转换
