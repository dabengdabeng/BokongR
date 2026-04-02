# 07b — mainwindow 教程（下：OC 指令 + 各页面 + 业务逻辑，v1.0 原版）

## 七、OC 指令按钮 — 阵列批量扫描发送（核心功能）

### 时序模式切换 → 自动启用/禁用 OC 按钮

```cpp
auto updateOcBtns = [this](int modeIdx) {
    m_timingMode = s_modes[modeIdx].code;          // 更新时序码
    const bool* flags = &s_modes[modeIdx].oc2;     // 指向6个使能标志
    for (int i = 0; i < 6; ++i)
        m_ocBtns[i]->setEnabled(flags[i]);         // 根据标志启用/禁用按钮
};
updateOcBtns(1);  // 初始选择 E48模式2
connect(timingRadioGroup, &QButtonGroup::idClicked, this, updateOcBtns);
```

**设计逻辑：**
1. `TimingInfo` 中 `oc2=true` 表示该模式支持 OC2 操作
2. 切换时序模式时，不支持的 OC 按钮自动变灰
3. 防止用户在不支持的模式下发送无效指令

### OC2：写所有芯片统一寄存器（批量扫描）

```cpp
connect(m_ocBtns[0], &QPushButton::clicked, this, [this]() {
    if (!m_db.isOpen()) { QMessageBox::warning(this, "提示", "请先打开数据库"); return; }
    if (!m_netClient.isConnected()) { QMessageBox::warning(this, "提示", "请先连接FPGA"); return; }

    int nl = m_lineEdit->text().toInt();
    int nc = m_colEdit->text().toInt();
    int interval = m_intervalEdit->text().toInt();

    // 从界面读取71个统一寄存器值
    quint32 regs[REG_COUNT];
    for (int i = 0; i < REG_COUNT; ++i) {
        bool ok; regs[i] = m_unifiedRegs[i]->text().toUInt(&ok, 16);
        if (!ok) regs[i] = 0;
    }

    // 遍历所有芯片，逐个发送
    int total = nl * nc;
    for (int y = 0; y < nl; ++y)
        for (int x = 0; x < nc; ++x) {
            int idx = y * nc + x + 1;  // 包序号从1开始
            auto frame = Frame::buildFrame(OC_WRITE_REGS, m_timingMode,
                nl, nc, x, y, idx, total, regs);
            m_netClient.send(frame);
            updateSendLog(frame);
            QThread::msleep(unsigned(interval));  // 间隔发送
        }
});
```

**关键设计：**

| 要素 | 说明 |
|------|------|
| **双重检查** | 必须同时打开数据库 + 连接 FPGA 才能发送 |
| **统一寄存器** | 所有芯片用同一套值（从 Page2 编辑框读取） |
| **包序号** | `idx = y * nc + x + 1`，从1开始（协议要求） |
| **总包数** | `total = nl * nc` |
| **间隔发送** | `QThread::msleep(interval)` 防止 FPGA 来不及处理 |

### `QThread::msleep()` — 阻塞延时

```cpp
QThread::msleep(unsigned(interval));  // 单位：毫秒
```

这是 `QThread` 的静态方法，让**当前线程**休眠指定毫秒数。

**注意：** 这会阻塞 UI 线程！发送期间界面会卡住。V1.0 为了简单直接这样用，后续版本应该改用 `QTimer` 或工作线程。

### OC3：写所有芯片 VM（从数据库读取）

```cpp
connect(m_ocBtns[1], &QPushButton::clicked, this, [this]() {
    // ... 检查 ...
    for (int y = 0; y < nl; ++y)
        for (int x = 0; x < nc; ++x) {
            VmParams vms[VM_COUNT];
            m_db.readChipVm(x, y, vms);  // 从数据库读每个芯片的VM值
            // ... 构建帧并发送 ...
        }
});
```

**与 OC2 的区别：** OC3 的每个芯片有自己的 VM 值，所以每次循环从数据库读取对应芯片的数据。

### OC8：写指定芯片 VM（单个芯片）

```cpp
connect(m_ocBtns[4], &QPushButton::clicked, this, [this]() {
    // ... 检查 ...
    int cx = m_chipXEdit->text().toInt();  // 从控制面板读芯片坐标
    int cy = m_chipYEdit->text().toInt();
    VmParams vms[VM_COUNT];
    m_db.readChipVm(cx, cy, vms);  // 从数据库读

    auto frame = Frame::buildVmFrame(OC_WRITE_VM_CHIP, m_timingMode,
        nl, nc, cx, cy, 1, 1, vms);  // 总包数=1, 当前包=1
    m_netClient.send(frame);
    // 只发一次，不需要循环
});
```

### OC9/OC7/OC12：读操作（空帧扫描）

```cpp
// OC9: 读寄存器 — 发空帧，FPGA 返回实际值
quint32 regs[REG_COUNT] = {};  // 全0，读操作不关心发送数据
for (int y = 0; y < nl; ++y)
    for (int x = 0; x < nc; ++x) {
        auto frame = Frame::buildFrame(OC_READ_REGS, m_timingMode,
            nl, nc, x, y, y*nc+x+1, total, regs);
        m_netClient.send(frame);
        QThread::msleep(interval);
    }
```

读操作发送全0数据帧，FPGA 收到后把实际寄存器值填入响应帧返回。

---

## 八、数据接收解析

```cpp
void MainWindow::onDataReceived(const QByteArray& data)
{
    if (!Frame::checkHeader(data)) return;  // 同步头不对就丢掉

    quint8 oc = Frame::getOcCode(data);
    int cx = Frame::getChipX(data);
    int cy = Frame::getChipY(data);

    if (oc == OC_READ_REGS) {
        auto r = Frame::parseRegRead(data);
        if (!r.valid) return;

        // 格式化输出到接收日志
        QString text = QString("寄存器回读 芯片(%1,%2):").arg(cx).arg(cy);
        for (int i = 0; i < REG_COUNT; ++i) {
            if (i % 4 == 0) text += "\n";  // 每4个换行
            int addr = regAddr(i);
            text += QString(" R%1=%2")
                .arg(addr, 2, 16, QChar('0')).toUpper()        // 地址
                .arg(r.regs[i], 8, 16, QChar('0')).toUpper();  // 值
        }
        m_logRecv->append(text);
    }
}
```

**`QString` 链式 `arg()`：**
```cpp
QString("R%1=%2").arg(addr, 2, 16, QChar('0')).arg(val, 8, 16, QChar('0'));
//  R20=A0A0A0A0
```

多个 `%1, %2, ...` 按顺序用 `arg()` 填充。

---

## 九、Page2：统一寄存器

### 创建寄存器编辑区

```cpp
// 6个分组，左3右3
for (int gi = 0; gi < REG_GROUP_COUNT; ++gi) {
    auto* box = createRegGroup(s_regGroups[gi], m_unifiedRegs);
    if (gi < 3) leftCol->addWidget(box);
    else        rightCol->addWidget(box);
}
```

布局效果（v1.0 带自定义列数）：
```
┌RDD──────┐  ┌R50~R5F──────────────────────────┐
│RDD [____]│  │R50[____] R51[____] R52[____] R53[____]│
└──────────┘  │R54[____] ...                      │
┌R20~R2F──┐  └──────────────────────────────────┘
│R20[_] R21[_] R22[_] R23[_]│  ┌R60~R65──────────────┐
│R24[_] R25[_] R26[_] R27[_]│  │R60[_] R61[_] R62[_]  │
│...                        │  │R63[_] R64[_] R65[_]  │
└───────────────────────────┘  └───────────────────────┘
┌R30~R3F──┐  ┌R70~R7F──────────────────────────┐
│...       │  │...                               │
└──────────┘  └──────────────────────────────────┘
```

### 从数据库加载

```cpp
connect(loadBtn, &QPushButton::clicked, this, [this]() {
    if (!m_db.isOpen()) { ... return; }
    quint32 regs[REG_COUNT];
    if (m_db.readUnifiedRegs(regs)) {
        for (int i = 0; i < REG_COUNT; ++i)
            m_unifiedRegs[i]->setText(
                QString("%1").arg(regs[i], 8, 16, QChar('0')).toUpper());
        appendLog("统一寄存器已从数据库加载", false);
    }
});
```

---

## 十、Page3：指定芯片寄存器

与 Page2 类似，多了**芯片坐标选择器**：

```cpp
m_page3ChipX = new QSpinBox;
m_page3ChipX->setRange(0, 4095);

// 加载指定芯片
connect(loadBtn, &QPushButton::clicked, this, [this]() {
    int cx = m_page3ChipX->value(), cy = m_page3ChipY->value();
    quint32 regs[REG_COUNT];
    if (m_db.readChipRegs(cx, cy, regs)) {
        for (int i = 0; i < REG_COUNT; ++i)
            m_chipRegs[i]->setText(
                QString("%1").arg(regs[i], 8, 16, QChar('0')).toUpper());
    }
});
```

`QSpinBox::value()` — 返回当前整数值。

---

## 十一、Page4：VM 参数

```cpp
// 4×4 网格: VM00~VM33
for (int i = 0; i < VM_COUNT; ++i) {
    int row = i / 4;
    int colBase = (i % 4) * 5;  // 每组占5列: 标签+I标签+I框+Q标签+Q框

    // VM00  I:[256] Q:[256]  VM01  I:[256] Q:[256] ...
    vmGrid->addWidget(label,  row, colBase);
    vmGrid->addWidget(m_vmI[i], row, colBase + 2);
    vmGrid->addWidget(m_vmQ[i], row, colBase + 4);
}
```

**GridLayout 列分布（每组5列）：**
```
列:  0    1   2    3   4   | 5    6   7    8   9   | ...
    VM00 I: [256] Q: [256] | VM01 I: [256] Q: [256] |
    VM10 I: [256] Q: [256] | VM11 I: [256] Q: [256] |
    VM20 ...                | VM21 ...                |
    VM30 ...                | VM31 ...                |
```

---

## 十二、辅助函数

### updateSendLog — 帧数据十六进制显示

```cpp
void MainWindow::updateSendLog(const QByteArray& frame)
{
    auto* p = reinterpret_cast<const quint8*>(frame.constData());
    for (int i = 0; i < frame.size(); ++i) {
        if (i > 0) {
            if (i % 16 == 0) text += "\n";  // 每16字节换行
            else text += " ";
        }
        text += QString("%1").arg(p[i], 2, 16, QChar('0')).toUpper();
        //  每个字节 → 2位十六进制，如 "55 AA AA 55"
    }
    m_logSend->append(text);
}
```

输出：
```
55 AA AA 55 00 00 00 10 00 00 00 00 00 00 00 00
00 00 00 00 11 02 00 00 00 00 00 00 A0 A0 A0 A0
...
7E 7E 7E 7E
```

### appendLog — 带时间戳的日志

```cpp
void MainWindow::appendLog(const QString& text, bool isSend)
{
    auto& edit = isSend ? *m_logSend : *m_logRecv;
    //     ↑ 引用别名，避免写两遍
    QString ts = QTime::currentTime().toString("HH:mm:ss.zzz");
    //                                               ↑ 毫秒精度
    edit.append(ts + " " + text);
}
```

---

## 十三、v1.0 完整数据流总结

```
用户操作
  │
  ├─ 点击"打开数据库" → DatabaseManager::open() → 成功
  ├─ 点击"连接"      → NetClient::connectTo()  → 成功
  │
  ├─ 在Page2编辑寄存器值
  │    └─ 点击"保存到数据库" → DatabaseManager::writeUnifiedRegs()
  │
  ├─ 选择时序模式 → 自动启用/禁用OC按钮
  │
  └─ 点击"OC2 写寄存器"
       │
       ├─ 从Page2编辑框读取71个寄存器值
       │
       ├─ 循环每个芯片 (x,y):
       │    ├─ Frame::buildFrame(OC2, mode, nl, nc, x, y, idx, total, regs)
       │    ├─ NetClient::send(frame)  → TCP发送到FPGA
       │    ├─ updateSendLog(frame)    → 显示在发送日志
       │    └─ QThread::msleep(间隔)
       │
       └─ FPGA返回数据 → onDataReceived()
            ├─ Frame::checkHeader()
            ├─ Frame::getOcCode()
            ├─ Frame::parseRegRead() / parseVmRead()
            └─ m_logRecv->append(解析结果)
```
