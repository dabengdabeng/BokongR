# 07a — mainwindow 教程（上：静态数据 + 工具栏 + 布局 + QSS 样式）

这是 V1.0 项目中**最大**的文件（910行）。包含所有界面创建和业务逻辑。

---

## 一、静态数据定义

### TimingInfo — 时序模式详细信息

```cpp
struct TimingInfo {
    const char* name;          // 模式名称
    quint8 code;               // 时序码
    bool oc2, oc3, oc9, oc7, oc8, oc12;  // 该模式支持哪些OC操作
};

static const TimingInfo s_modes[] = {
    {"E48 模式1", E48_MODE1, true,  false, false, false, false, false},
    {"E48 模式2", E48_MODE2, true,  true,  false, false, false, false},
    {"E48 模式3", E48_MODE3, true,  true,  true,  true,  true,  true},
    {"E62 模式1", E62_MODE1, true,  false, false, false, false, false},
    {"E62 模式2", E62_MODE2, true,  false, true,  false, false, false},
};
```

**设计亮点：** 不同时序模式下，芯片支持的操作不同。比如 E48 模式1 只支持 OC2（写寄存器），而 E48 模式3 支持全部操作。界面上的 OC 按钮会根据当前时序模式**自动启用/禁用**。

### RegGroupDef — 寄存器分组定义

```cpp
struct RegGroupDef {
    const char* name;   // 分组名
    int start;          // 起始索引
    int count;          // 数量
    int columns;        // 每行显示几列
};

static const RegGroupDef s_regGroups[] = {
    {"RDD",      0,   1,  1},   // 1个，独占一行
    {"R20~R2F",  1,  16,  4},   // 16个，每行4个
    {"R30~R3F", 17,  16,  4},
    {"R50~R5F", 33,  16,  4},
    {"R60~R65", 49,   6,  3},   // 6个，每行3个
    {"R70~R7F", 55,  16,  4},
};
```

**`columns` 字段** 控制每组内部每行显示几个寄存器。RDD 只有1个独占一行，偏置组16个排成4列。

### createRegGroup — 动态创建寄存器分组控件

```cpp
static QGroupBox* createRegGroup(const RegGroupDef& g, QLineEdit* edits[])
{
    auto* box = new QGroupBox(g.name);
    auto* grid = new QGridLayout(box);

    for (int i = 0; i < g.count; ++i) {
        int idx = g.start + i;
        int addr = regAddr(idx);  // 索引→地址映射

        // 动态生成寄存器名称
        QString name = (idx == 0) ? QString("RDD")
            : QString("R%1").arg(addr, 2, 16, QChar('0')).toUpper();
        // 例: addr=0x20 → "R20", addr=0x2A → "R2A"

        int row = i / g.columns;        // 根据列数计算行号
        int col = (i % g.columns) * 2;  // 每个寄存器占2格（标签+输入框）

        auto* label = new QLabel(name);
        edits[idx] = new QLineEdit("00000000");
        grid->addWidget(label, row, col);
        grid->addWidget(edit, row, col + 1);
    }
    return box;
}
```

**关键设计：** 这个函数是**静态函数**（不属于任何类），通过 `edits[]` 数组直接把创建的 QLineEdit 指针存到外部数组中。这样 mainwindow 的成员数组 `m_unifiedRegs[71]` 和 `m_chipRegs[71]` 就被填充了。

---

## 二、构造函数

```cpp
MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
{
    setWindowTitle("BokongR - 波控上位机 v1.0");
    resize(1440, 900);
    setDockNestingEnabled(true);  // ← 允许 Dock 嵌套停靠
```

**`setDockNestingEnabled(true)`** — 允许 Dock 面板嵌套（一个 Dock 区域内可以放多个 Dock）。默认情况下 Dock 只能放在四个边缘区域之一。

```cpp
    setupStyle();     // 第1步：全局样式
    setupToolbar();   // 第2步：工具栏
    setupLayout();    // 第3步：主布局

    // 第4步：连接网络信号
    connect(&m_netClient, &NetClient::connected,
            this, &MainWindow::onSocketConnected);
    connect(&m_netClient, &NetClient::disconnected, this, [this]() {
        m_connectBtn->setEnabled(true);
        m_disconnectBtn->setEnabled(false);
        m_statusLabel->setText("● 已断开");
    });
```

**注意 disconnected 用 lambda 而不是单独的槽函数。** 只有3行代码，不值得单独定义。

---

## 三、setupToolbar — 工具栏

```cpp
void MainWindow::setupToolbar()
{
    auto* tb = addToolBar("主工具栏");
    tb->setMovable(false);
    tb->setStyleSheet("QToolBar { spacing: 6px; padding: 2px; }");
    //               ↑ 工具栏自身的局部样式
```

**局部 QSS：** 可以给单个控件设置样式表，不影响全局。

```cpp
    m_ipEdit = new QLineEdit("192.168.1.10");  // 默认 FPGA IP
    m_portSpin->setValue(7);                    // 默认端口7
    m_intervalEdit = new QLineEdit("250");
    m_intervalEdit->setValidator(new QIntValidator(10, 10000, this));
    //                         ↑ 限制只能输入 10~10000 的整数
```

**`QIntValidator`** — 输入验证器。用户无法输入非数字字符，且值限制在指定范围内。

```cpp
    // 彩色状态标签
    m_statusLabel = new QLabel("● 未连接");
    m_statusLabel->setStyleSheet("color: #888; font-weight: bold; padding: 0 8px;");
    statusBar()->addWidget(m_statusLabel, 1);
    //                                      ↑ stretch=1，占据剩余空间
```

**`addWidget(widget, stretch)`** — 第二个参数是拉伸因子。`1` 表示这个标签会占据状态栏的剩余空间，文字左对齐。

---

## 四、setupLayout — 三区布局

V1.0 的布局是**三个独立 Dock 面板**，不是把 Tab 放在一个 Dock 里：

```cpp
void MainWindow::setupLayout()
{
    // 中央占位（必须有，否则 QMainWindow 不允许全 Dock 布局）
    auto* central = new QWidget;
    setCentralWidget(central);

    // ---- 左侧: 控制面板 ----
    auto* ctrlDock = new QDockWidget("控制面板", this);
    ctrlDock->setWidget(createControlPanel());
    ctrlDock->setFeatures(QDockWidget::DockWidgetMovable |
                          QDockWidget::DockWidgetFloatable |
                          QDockWidget::DockWidgetClosable);  // ← 可关闭
    ctrlDock->setMinimumWidth(260);
    addDockWidget(Qt::LeftDockWidgetArea, ctrlDock);

    // ---- 右侧: 数据编辑区 (Tab) ----
    auto* dataDock = new QDockWidget("数据编辑", this);
    auto* dataTab = new QTabWidget;
    dataTab->addTab(createPage2(), "OC2 统一寄存器");
    dataTab->addTab(createPage3(), "OC2 指定芯片");
    dataTab->addTab(createPage4(), "OC3 VM参数");
    dataDock->setWidget(dataTab);
    addDockWidget(Qt::RightDockWidgetArea, dataDock);

    // ---- 底部: 日志区 ----
    auto* logDock = new QDockWidget("通信日志", this);
    auto* logTab = new QTabWidget;
    // ... 发送日志 + 接收日志 ...
    addDockWidget(Qt::BottomDockWidgetArea, logDock);

    // 初始大小
    resizeDocks({ctrlDock}, {280}, Qt::Horizontal);
    resizeDocks({logDock}, {250}, Qt::Vertical);
```

### 视图菜单 — 恢复被关闭的面板

```cpp
    auto* viewMenu = menuBar()->addMenu("视图(&V)");
    for (auto* dock : findChildren<QDockWidget*>())
        viewMenu->addAction(dock->toggleViewAction());
```

**`findChildren<QDockWidget*>()`** — 找出本窗口所有的 DockWidget。
**`toggleViewAction()`** — Qt 内置方法，返回一个 QAction，勾选/取消对应显示/隐藏该 Dock。

用户关掉了某个面板后，可以通过"视图"菜单勾选恢复。(&V) 是 Alt 快捷键。

---

## 五、setupStyle — 完整 QSS 样式表

V1.0 有约 100 行 QSS（Qt Style Sheet），类似网页 CSS：

```cpp
void MainWindow::setupStyle()
{
    QFont appFont("Microsoft YaHei", 9);
    QApplication::setFont(appFont);

    setStyleSheet(R"(
        /* 原始字符串 R"(...)" 可以自由换行，不用转义 */

        QMainWindow { background: #f0f0f0; }

        QGroupBox {
            font-weight: bold;
            border: 1px solid #c8ccd0;
            border-radius: 4px;
            margin-top: 10px;    /* 标题留白 */
            padding-top: 14px;
        }
        QGroupBox::title {
            subcontrol-origin: margin;
            left: 10px;
            color: #2c5aa0;     /* 蓝色标题 */
        }

        QLineEdit {
            border: 1px solid #b0b8c0;
            border-radius: 3px;
            padding: 3px 5px;
            background: white;
        }
        QLineEdit:focus {
            border: 1px solid #2c5aa0;  /* 聚焦时蓝色边框 */
        }

        QPushButton {
            background: qlineargradient(...);  /* 渐变背景 */
            border: 1px solid #a0a8b0;
            border-radius: 4px;
            padding: 5px 14px;
        }
        QPushButton:hover { ... }      /* 鼠标悬停 */
        QPushButton:pressed { ... }    /* 按下 */
        QPushButton:disabled { ... }   /* 禁用 */

        /* 深色日志区 */
        QTextEdit {
            background: #1e1e2e;     /* 深色背景 */
            color: #cdd6f4;          /* 浅色文字 */
            font-family: "Consolas";
        }

        QTabBar::tab:selected {
            color: #2c5aa0;          /* 选中标签蓝色 */
            font-weight: bold;
        }
    )");
}
```

### QSS 常用选择器

| 选择器 | 含义 | 示例 |
|--------|------|------|
| `QPushButton` | 所有按钮 | `QPushButton { color: red; }` |
| `QPushButton:hover` | 鼠标悬停状态 | `QPushButton:hover { background: blue; }` |
| `QPushButton:disabled` | 禁用状态 | `QPushButton:disabled { color: gray; }` |
| `QGroupBox::title` | 子控件 | `QGroupBox::title { color: blue; }` |
| `#myObject` | 按对象名 | `#connectBtn { background: green; }` |

### C++ 原始字符串 `R"(...)"`

```cpp
setStyleSheet(R"(
    QPushButton { color: red; }
)");
```

`R"(...)"` 是 C++11 原始字符串。里面的内容不需要转义（引号、换行都直接写）。非常适合嵌入多行 QSS/SQL。

---

## 六、网络槽函数 — 彩色状态

```cpp
void MainWindow::onConnect()
{
    m_netClient.connectTo(m_ipEdit->text().trimmed(),  // trimmed() 去前后空格
                          quint16(m_portSpin->value()));
    m_statusLabel->setText("● 连接中...");
    m_statusLabel->setStyleSheet(
        "color: #c0a000; font-weight: bold; padding: 0 8px;");  // 黄色
}

void MainWindow::onSocketConnected()
{
    m_statusLabel->setText("● 已连接");
    m_statusLabel->setStyleSheet(
        "color: #2e8b57; font-weight: bold; ...");  // 绿色
}

void MainWindow::onSocketError(const QString& err)
{
    m_statusLabel->setText("● 错误");
    m_statusLabel->setStyleSheet(
        "color: #dc143c; font-weight: bold; ...");  // 红色
}
```

用颜色直观表示连接状态：
- 灰色 `#888` → 未连接
- 黄色 `#c0a000` → 连接中
- 绿色 `#2e8b57` → 已连接
- 红色 `#dc143c` → 出错
