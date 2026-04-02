#include "mainwindow.h"
#include "core/frame.h"
#include <QApplication>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QDockWidget>
#include <QTabWidget>
#include <QMenuBar>
#include <QScrollArea>
#include <QToolBar>
#include <QStatusBar>
#include <QMessageBox>
#include <QFileDialog>
#include <QIntValidator>
#include <QThread>
#include <QTime>
#include <QFont>
#include <QFrame>

// ============================================================
// 静态数据
// ============================================================

struct TimingInfo {
    const char* name;
    quint8 code;
    bool oc2, oc3, oc9, oc7, oc8, oc12;
};

static const TimingInfo s_modes[] = {
    {"E48 模式1", E48_MODE1, true,  false, false, false, false, false},
    {"E48 模式2", E48_MODE2, true,  true,  false, false, false, false},
    {"E48 模式3", E48_MODE3, true,  true,  true,  true,  true,  true},
    {"E62 模式1", E62_MODE1, true,  false, false, false, false, false},
    {"E62 模式2", E62_MODE2, true,  false, true,  false, false, false},
};

static int regAddr(int index)
{
    if (index == 0)                  return 0xDD;
    if (index >= 1  && index <= 16)  return 0x20 + (index - 1);
    if (index >= 17 && index <= 32)  return 0x30 + (index - 17);
    if (index >= 33 && index <= 48)  return 0x50 + (index - 33);
    if (index >= 49 && index <= 54)  return 0x60 + (index - 49);
    if (index >= 55 && index <= 70)  return 0x70 + (index - 55);
    return 0;
}

struct RegGroupDef {
    const char* name;
    int start;
    int count;
    int columns;
};

static const RegGroupDef s_regGroups[] = {
    {"RDD",          0,   1,  1},
    {"R20~R2F",      1,  16,  4},
    {"R30~R3F",     17,  16,  4},
    {"R50~R5F",     33,  16,  4},
    {"R60~R65",     49,   6,  3},
    {"R70~R7F",     55,  16,  4},
};
static constexpr int REG_GROUP_COUNT = 6;

static QGroupBox* createRegGroup(const RegGroupDef& g, QLineEdit* edits[])
{
    auto* box = new QGroupBox(g.name);
    auto* grid = new QGridLayout(box);
    grid->setSpacing(4);

    for (int i = 0; i < g.count; ++i) {
        int idx = g.start + i;
        int addr = regAddr(idx);
        QString name = (idx == 0) ? QString("RDD")
            : QString("R%1").arg(addr, 2, 16, QChar('0')).toUpper();

        int row = i / g.columns;
        int col = (i % g.columns) * 2;

        auto* label = new QLabel(name);
        label->setFixedWidth(36);
        label->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        grid->addWidget(label, row, col);

        auto* edit = new QLineEdit("00000000");
        edit->setFixedWidth(72);
        edit->setAlignment(Qt::AlignCenter);
        edit->setMaxLength(8);
        edits[idx] = edit;
        grid->addWidget(edit, row, col + 1);
    }
    return box;
}

// ============================================================
// 构造函数
// ============================================================
MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
{
    setWindowTitle("BokongR - 波控上位机 v1.0");
    resize(1440, 900);
    setDockNestingEnabled(true);

    setupStyle();
    setupToolbar();
    setupLayout();

    connect(&m_netClient, &NetClient::connected,
            this, &MainWindow::onSocketConnected);
    connect(&m_netClient, &NetClient::disconnected, this, [this]() {
        m_connectBtn->setEnabled(true);
        m_disconnectBtn->setEnabled(false);
        m_statusLabel->setText("● 已断开");
    });
    connect(&m_netClient, &NetClient::errorOccurred,
            this, &MainWindow::onSocketError);
    connect(&m_netClient, &NetClient::dataReceived,
            this, &MainWindow::onDataReceived);
}

// ============================================================
void MainWindow::setupToolbar()
{
    auto* tb = addToolBar("主工具栏");
    tb->setMovable(false);
    tb->setStyleSheet("QToolBar { spacing: 6px; padding: 2px; }");

    tb->addWidget(new QLabel(" IP:"));
    m_ipEdit = new QLineEdit("192.168.1.10");
    m_ipEdit->setFixedWidth(110);
    m_ipEdit->setAlignment(Qt::AlignCenter);
    tb->addWidget(m_ipEdit);

    tb->addWidget(new QLabel(" 端口:"));
    m_portSpin = new QSpinBox;
    m_portSpin->setRange(1, 65535);
    m_portSpin->setValue(7);
    m_portSpin->setFixedWidth(65);
    tb->addWidget(m_portSpin);

    m_connectBtn = new QPushButton("🔗 连接");
    m_disconnectBtn = new QPushButton("✂ 断开");
    m_disconnectBtn->setEnabled(false);
    tb->addWidget(m_connectBtn);
    tb->addWidget(m_disconnectBtn);

    tb->addSeparator();
    tb->addWidget(new QLabel(" 发送间隔(ms):"));
    m_intervalEdit = new QLineEdit("250");
    m_intervalEdit->setFixedWidth(55);
    m_intervalEdit->setAlignment(Qt::AlignCenter);
    m_intervalEdit->setValidator(new QIntValidator(10, 10000, this));
    tb->addWidget(m_intervalEdit);

    // 状态栏
    m_statusLabel = new QLabel("● 未连接");
    m_statusLabel->setStyleSheet("color: #888; font-weight: bold; padding: 0 8px;");
    statusBar()->addWidget(m_statusLabel, 1);

    connect(m_connectBtn, &QPushButton::clicked, this, &MainWindow::onConnect);
    connect(m_disconnectBtn, &QPushButton::clicked, this, &MainWindow::onDisconnect);
}

// ============================================================
void MainWindow::setupLayout()
{
    // ---- 中央占位 ----
    auto* central = new QWidget;
    setCentralWidget(central);

    // ---- 左侧: 控制面板 Dock ----
    auto* ctrlDock = new QDockWidget("控制面板", this);
    ctrlDock->setWidget(createControlPanel());
    ctrlDock->setFeatures(QDockWidget::DockWidgetMovable |
                          QDockWidget::DockWidgetFloatable |
                          QDockWidget::DockWidgetClosable);
    ctrlDock->setMinimumWidth(260);
    addDockWidget(Qt::LeftDockWidgetArea, ctrlDock);

    // ---- 右侧: 数据编辑区 (Tab) ----
    auto* dataDock = new QDockWidget("数据编辑", this);
    auto* dataTab = new QTabWidget;
    dataTab->addTab(createPage2(), "OC2 统一寄存器");
    dataTab->addTab(createPage3(), "OC2 指定芯片");
    dataTab->addTab(createPage4(), "OC3 VM参数");
    dataDock->setWidget(dataTab);
    dataDock->setFeatures(QDockWidget::DockWidgetMovable |
                          QDockWidget::DockWidgetFloatable |
                          QDockWidget::DockWidgetClosable);
    addDockWidget(Qt::RightDockWidgetArea, dataDock);

    // ---- 底部: 日志区 (Tab) ----
    auto* logDock = new QDockWidget("通信日志", this);
    auto* logTab = new QTabWidget;

    auto* sendW = new QWidget;
    auto* sendL = new QVBoxLayout(sendW);
    sendL->setContentsMargins(0, 0, 0, 0);
    m_logSend = new QTextEdit;
    m_logSend->setReadOnly(true);
    sendL->addWidget(m_logSend);
    logTab->addTab(sendW, "📤 发送日志");

    auto* recvW = new QWidget;
    auto* recvL = new QVBoxLayout(recvW);
    recvL->setContentsMargins(0, 0, 0, 0);
    m_logRecv = new QTextEdit;
    m_logRecv->setReadOnly(true);
    recvL->addWidget(m_logRecv);
    logTab->addTab(recvW, "📥 接收日志");

    logDock->setWidget(logTab);
    logDock->setFeatures(QDockWidget::DockWidgetMovable |
                         QDockWidget::DockWidgetFloatable |
                         QDockWidget::DockWidgetClosable);
    addDockWidget(Qt::BottomDockWidgetArea, logDock);

    // ---- 初始大小比例 ----
    resizeDocks({ctrlDock}, {280}, Qt::Horizontal);
    resizeDocks({logDock}, {250}, Qt::Vertical);

    // ---- 视图菜单 ----
    auto* viewMenu = menuBar()->addMenu("视图(&V)");
    for (auto* dock : findChildren<QDockWidget*>())
        viewMenu->addAction(dock->toggleViewAction());
}

// ============================================================
void MainWindow::setupStyle()
{
    // 全局字体
    QFont appFont("Microsoft YaHei", 9);
    QApplication::setFont(appFont);

    // 全局样式表
    setStyleSheet(R"(
        /* 主窗口 */
        QMainWindow { background: #f0f0f0; }
        QMainWindow::separator { background: #c0c0c0; width: 3px; height: 3px; }

        /* DockWidget 标题栏 */
        QDockWidget { font-weight: bold; }
        QDockWidget::title {
            background: #e0e4e8;
            padding: 5px 8px;
            border-bottom: 1px solid #c0c0c0;
        }

        /* GroupBox */
        QGroupBox {
            font-weight: bold;
            border: 1px solid #c8ccd0;
            border-radius: 4px;
            margin-top: 10px;
            padding-top: 14px;
        }
        QGroupBox::title {
            subcontrol-origin: margin;
            left: 10px;
            padding: 0 4px;
            color: #2c5aa0;
        }

        /* 输入框 */
        QLineEdit {
            border: 1px solid #b0b8c0;
            border-radius: 3px;
            padding: 3px 5px;
            background: white;
            selection-background-color: #2c5aa0;
        }
        QLineEdit:focus {
            border: 1px solid #2c5aa0;
        }

        /* SpinBox */
        QSpinBox {
            border: 1px solid #b0b8c0;
            border-radius: 3px;
            padding: 2px 4px;
            background: white;
        }

        /* 按钮 */
        QPushButton {
            background: qlineargradient(x1:0, y1:0, x2:0, y2:1,
                stop:0 #f8f8f8, stop:1 #e0e0e0);
            border: 1px solid #a0a8b0;
            border-radius: 4px;
            padding: 5px 14px;
            min-height: 22px;
        }
        QPushButton:hover {
            background: qlineargradient(x1:0, y1:0, x2:0, y2:1,
                stop:0 #e8f0ff, stop:1 #c8d8f0);
            border-color: #2c5aa0;
        }
        QPushButton:pressed {
            background: #c0d0e8;
        }
        QPushButton:disabled {
            background: #e8e8e8;
            color: #a0a0a0;
            border-color: #c0c0c0;
        }

        /* Tab */
        QTabWidget::pane {
            border: 1px solid #c0c0c0;
            background: white;
        }
        QTabBar::tab {
            background: #e8ecf0;
            border: 1px solid #c0c0c0;
            border-bottom: none;
            padding: 6px 16px;
            margin-right: 2px;
            border-top-left-radius: 4px;
            border-top-right-radius: 4px;
        }
        QTabBar::tab:selected {
            background: white;
            border-bottom: 1px solid white;
            font-weight: bold;
            color: #2c5aa0;
        }
        QTabBar::tab:hover:!selected {
            background: #f0f4ff;
        }

        /* 日志区 */
        QTextEdit {
            background: #1e1e2e;
            color: #cdd6f4;
            font-family: "Consolas", "Microsoft YaHei";
            font-size: 9pt;
            border: 1px solid #c0c0c0;
            selection-background-color: #45475a;
        }

        /* 工具栏 */
        QToolBar {
            background: #f8f9fa;
            border-bottom: 1px solid #d0d0d0;
            spacing: 4px;
            padding: 2px 4px;
        }

        /* 状态栏 */
        QStatusBar {
            background: #f0f0f0;
            border-top: 1px solid #d0d0d0;
        }

        /* 菜单 */
        QMenuBar {
            background: #f0f2f4;
            border-bottom: 1px solid #d0d0d0;
        }
        QMenuBar::item:selected {
            background: #d0d8e0;
        }
    )");
}
// ============================================================
// 网络
// ============================================================
void MainWindow::onConnect()
{
    m_netClient.connectTo(m_ipEdit->text().trimmed(),
                          quint16(m_portSpin->value()));
    m_statusLabel->setText("● 连接中...");
    m_statusLabel->setStyleSheet("color: #c0a000; font-weight: bold; padding: 0 8px;");
}

void MainWindow::onDisconnect() { m_netClient.disconnect(); }

void MainWindow::onSocketConnected()
{
    m_connectBtn->setEnabled(false);
    m_disconnectBtn->setEnabled(true);
    m_statusLabel->setText("● 已连接");
    m_statusLabel->setStyleSheet("color: #2e8b57; font-weight: bold; padding: 0 8px;");
    appendLog("FPGA 连接成功", false);
}

void MainWindow::onSocketError(const QString& err)
{
    m_statusLabel->setText("● 错误");
    m_statusLabel->setStyleSheet("color: #dc143c; font-weight: bold; padding: 0 8px;");
    m_connectBtn->setEnabled(true);
    m_disconnectBtn->setEnabled(false);
    QMessageBox::warning(this, "连接错误", err);
}

void MainWindow::onDataReceived(const QByteArray& data)
{
    if (!Frame::checkHeader(data)) return;
    quint8 oc = Frame::getOcCode(data);
    int cx = Frame::getChipX(data);
    int cy = Frame::getChipY(data);

    if (oc == OC_READ_REGS) {
        auto r = Frame::parseRegRead(data);
        if (!r.valid) return;
        QString text = QString("寄存器回读 芯片(%1,%2):").arg(cx).arg(cy);
        for (int i = 0; i < REG_COUNT; ++i) {
            if (i % 4 == 0) text += "\n";
            int addr = regAddr(i);
            text += QString(" R%1=%2")
                .arg(addr, 2, 16, QChar('0')).toUpper()
                .arg(r.regs[i], 8, 16, QChar('0')).toUpper();
        }
        m_logRecv->append(text);
    } else if (oc == OC_READ_VM) {
        auto r = Frame::parseVmRead(data);
        if (!r.valid) return;
        QString text = QString("VM回读 芯片(%1,%2):").arg(cx).arg(cy);
        for (int i = 0; i < VM_COUNT; ++i) {
            text += QString("\nVM%1: I=%2 Q=%3")
                .arg(i, 2, 10, QChar('0'))
                .arg(r.vms[i].i_val).arg(r.vms[i].q_val);
        }
        m_logRecv->append(text);
    } else {
        m_logRecv->append(QString("收到 OC=0x%1 芯片(%2,%3) len=%4")
            .arg(oc, 2, 16, QChar('0')).toUpper()
            .arg(cx).arg(cy).arg(data.size()));
    }
}
// ============================================================
// 控制面板
// ============================================================
QWidget* MainWindow::createControlPanel()
{
    auto* scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);

    auto* container = new QWidget;
    auto* layout = new QVBoxLayout(container);
    layout->setSpacing(8);
    layout->setContentsMargins(8, 8, 8, 8);

    // ---- 数据库 ----
    auto* dbGroup = new QGroupBox("💾 数据库");
    auto* dbLay = new QVBoxLayout(dbGroup);
    dbLay->setSpacing(4);
    m_pathEdit = new QLineEdit;
    m_pathEdit->setPlaceholderText("选择数据库文件(.db)");
    dbLay->addWidget(m_pathEdit);
    auto* dbBtnRow = new QHBoxLayout;
    auto* loadBtn   = new QPushButton("打开");
    auto* createBtn = new QPushButton("新建");
    dbBtnRow->addWidget(loadBtn);
    dbBtnRow->addWidget(createBtn);
    dbLay->addLayout(dbBtnRow);
    layout->addWidget(dbGroup);

    connect(loadBtn, &QPushButton::clicked, this, [this]() {
        QString path = QFileDialog::getOpenFileName(this, "打开数据库",
            m_pathEdit->text(), "DB文件 (*.db)");
        if (path.isEmpty()) return;
        if (m_db.open(path)) {
            m_pathEdit->setText(path);
            int nl = 0, nc = 0;
            if (m_db.readScales(nl, nc)) {
                m_lineEdit->setText(QString::number(nl));
                m_colEdit->setText(QString::number(nc));
            }
            appendLog("数据库加载成功: " + path, false);
        } else {
            QMessageBox::warning(this, "错误", "无法打开数据库");
        }
    });

    connect(createBtn, &QPushButton::clicked, this, [this]() {
        QString path = QFileDialog::getSaveFileName(this, "新建数据库",
            m_pathEdit->text(), "DB文件 (*.db)");
        if (path.isEmpty()) return;
        int nl = m_lineEdit->text().toInt();
        int nc = m_colEdit->text().toInt();
        if (m_db.create(path, nl, nc, 0, 0)) {
            m_pathEdit->setText(path);
            appendLog("数据库创建成功: " + path, false);
        } else {
            QMessageBox::warning(this, "错误", "无法创建数据库");
        }
    });

    // ---- 阵列参数 ----
    auto* paramGroup = new QGroupBox("📐 阵列参数");
    auto* paramLay = new QFormLayout(paramGroup);
    paramLay->setSpacing(4);
    m_lineEdit  = new QLineEdit("4");
    m_colEdit   = new QLineEdit("4");
    m_chipXEdit = new QLineEdit("0");
    m_chipYEdit = new QLineEdit("0");
    paramLay->addRow("行数:", m_lineEdit);
    paramLay->addRow("列数:", m_colEdit);
    paramLay->addRow("芯片X:", m_chipXEdit);
    paramLay->addRow("芯片Y:", m_chipYEdit);
    layout->addWidget(paramGroup);

    // ---- 时序模式 ----
    auto* timingGroup = new QGroupBox("⏱ 时序模式");
    auto* timingLay = new QVBoxLayout(timingGroup);
    timingLay->setSpacing(2);
    auto* timingRadioGroup = new QButtonGroup(this);
    for (int i = 0; i < 5; ++i) {
        auto* rb = new QRadioButton(s_modes[i].name);
        timingRadioGroup->addButton(rb, i);
        if (i == 1) rb->setChecked(true);
        timingLay->addWidget(rb);
    }
    layout->addWidget(timingGroup);

    // ---- 分隔线 ----
    auto* sep = new QFrame;
    sep->setFrameShape(QFrame::HLine);
    sep->setFrameShadow(QFrame::Sunken);
    layout->addWidget(sep);

    // ---- OC 指令 ----
    auto* ocGroup = new QGroupBox("⚡ OC 指令");
    auto* ocLay = new QGridLayout(ocGroup);
    ocLay->setSpacing(4);
    const char* ocNames[] = {"OC2 写寄存器", "OC3 写VM", "OC9 读寄存器",
                              "OC7 读VM", "OC8 写VM(指定)", "OC12 读测试"};
    for (int i = 0; i < 6; ++i) {
        m_ocBtns[i] = new QPushButton(ocNames[i]);
        ocLay->addWidget(m_ocBtns[i], i / 3, i % 3);
    }
    layout->addWidget(ocGroup);

    auto updateOcBtns = [this](int modeIdx) {
        m_timingMode = s_modes[modeIdx].code;
        const bool* flags = &s_modes[modeIdx].oc2;
        for (int i = 0; i < 6; ++i)
            m_ocBtns[i]->setEnabled(flags[i]);
    };
    updateOcBtns(1);
    connect(timingRadioGroup, &QButtonGroup::idClicked, this, updateOcBtns);

    // ---- OC 按钮事件 ----
    // OC2: 写所有芯片统一寄存器
    connect(m_ocBtns[0], &QPushButton::clicked, this, [this]() {
        if (!m_db.isOpen()) { QMessageBox::warning(this, "提示", "请先打开数据库"); return; }
        if (!m_netClient.isConnected()) { QMessageBox::warning(this, "提示", "请先连接FPGA"); return; }
        int nl = m_lineEdit->text().toInt();
        int nc = m_colEdit->text().toInt();
        int interval = m_intervalEdit->text().toInt();
        quint32 regs[REG_COUNT];
        for (int i = 0; i < REG_COUNT; ++i) {
            bool ok; regs[i] = m_unifiedRegs[i]->text().toUInt(&ok, 16);
            if (!ok) regs[i] = 0;
        }
        int total = nl * nc;
        for (int y = 0; y < nl; ++y)
            for (int x = 0; x < nc; ++x) {
                int idx = y * nc + x + 1;
                auto frame = Frame::buildFrame(OC_WRITE_REGS, m_timingMode,
                    nl, nc, x, y, idx, total, regs);
                m_netClient.send(frame);
                updateSendLog(frame);
                QThread::msleep(unsigned(interval));
            }
    });

    // OC3: 写所有芯片VM
    connect(m_ocBtns[1], &QPushButton::clicked, this, [this]() {
        if (!m_db.isOpen()) { QMessageBox::warning(this, "提示", "请先打开数据库"); return; }
        if (!m_netClient.isConnected()) { QMessageBox::warning(this, "提示", "请先连接FPGA"); return; }
        int nl = m_lineEdit->text().toInt();
        int nc = m_colEdit->text().toInt();
        int interval = m_intervalEdit->text().toInt();
        int total = nl * nc;
        for (int y = 0; y < nl; ++y)
            for (int x = 0; x < nc; ++x) {
                VmParams vms[VM_COUNT];
                m_db.readChipVm(x, y, vms);
                int idx = y * nc + x + 1;
                auto frame = Frame::buildVmFrame(OC_WRITE_VM_ALL, m_timingMode,
                    nl, nc, x, y, idx, total, vms);
                m_netClient.send(frame);
                updateSendLog(frame);
                QThread::msleep(unsigned(interval));
            }
    });

    // OC9: 读寄存器
    connect(m_ocBtns[2], &QPushButton::clicked, this, [this]() {
        if (!m_netClient.isConnected()) { QMessageBox::warning(this, "提示", "请先连接FPGA"); return; }
        int nl = m_lineEdit->text().toInt(), nc = m_colEdit->text().toInt();
        int interval = m_intervalEdit->text().toInt();
        quint32 regs[REG_COUNT] = {};
        int total = nl * nc;
        for (int y = 0; y < nl; ++y)
            for (int x = 0; x < nc; ++x) {
                auto frame = Frame::buildFrame(OC_READ_REGS, m_timingMode,
                    nl, nc, x, y, y*nc+x+1, total, regs);
                m_netClient.send(frame);
                updateSendLog(frame);
                QThread::msleep(unsigned(interval));
            }
    });

    // OC7: 读VM
    connect(m_ocBtns[3], &QPushButton::clicked, this, [this]() {
        if (!m_netClient.isConnected()) { QMessageBox::warning(this, "提示", "请先连接FPGA"); return; }
        int nl = m_lineEdit->text().toInt(), nc = m_colEdit->text().toInt();
        int interval = m_intervalEdit->text().toInt();
        VmParams vms[VM_COUNT] = {};
        int total = nl * nc;
        for (int y = 0; y < nl; ++y)
            for (int x = 0; x < nc; ++x) {
                auto frame = Frame::buildVmFrame(OC_READ_VM, m_timingMode,
                    nl, nc, x, y, y*nc+x+1, total, vms);
                m_netClient.send(frame);
                updateSendLog(frame);
                QThread::msleep(unsigned(interval));
            }
    });

    // OC8: 写指定芯片VM
    connect(m_ocBtns[4], &QPushButton::clicked, this, [this]() {
        if (!m_db.isOpen()) { QMessageBox::warning(this, "提示", "请先打开数据库"); return; }
        if (!m_netClient.isConnected()) { QMessageBox::warning(this, "提示", "请先连接FPGA"); return; }
        int nl = m_lineEdit->text().toInt(), nc = m_colEdit->text().toInt();
        int cx = m_chipXEdit->text().toInt(), cy = m_chipYEdit->text().toInt();
        VmParams vms[VM_COUNT];
        m_db.readChipVm(cx, cy, vms);
        auto frame = Frame::buildVmFrame(OC_WRITE_VM_CHIP, m_timingMode,
            nl, nc, cx, cy, 1, 1, vms);
        m_netClient.send(frame);
        updateSendLog(frame);
    });

    // OC12: 读测试
    connect(m_ocBtns[5], &QPushButton::clicked, this, [this]() {
        if (!m_netClient.isConnected()) { QMessageBox::warning(this, "提示", "请先连接FPGA"); return; }
        int nl = m_lineEdit->text().toInt(), nc = m_colEdit->text().toInt();
        int interval = m_intervalEdit->text().toInt();
        quint32 regs[REG_COUNT] = {};
        int total = nl * nc;
        for (int y = 0; y < nl; ++y)
            for (int x = 0; x < nc; ++x) {
                auto frame = Frame::buildFrame(OC_READ_OC12, m_timingMode,
                    nl, nc, x, y, y*nc+x+1, total, regs);
                m_netClient.send(frame);
                updateSendLog(frame);
                QThread::msleep(unsigned(interval));
            }
    });

    layout->addStretch();
    scroll->setWidget(container);
    return scroll;
}
// ============================================================
// Page2: 统一寄存器
// ============================================================
QWidget* MainWindow::createPage2()
{
    auto* scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);

    auto* container = new QWidget;
    auto* mainLayout = new QVBoxLayout(container);
    mainLayout->setSpacing(6);
    mainLayout->setContentsMargins(4, 4, 4, 4);

    // 按钮行
    auto* btnLayout = new QHBoxLayout;
    auto* loadBtn = new QPushButton("📥 从数据库加载");
    auto* saveBtn = new QPushButton("💾 保存到数据库");
    btnLayout->addWidget(loadBtn);
    btnLayout->addWidget(saveBtn);
    btnLayout->addStretch();
    mainLayout->addLayout(btnLayout);

    // 寄存器分组: 左3 右3 竖排
    auto* hLayout = new QHBoxLayout;
    auto* leftCol = new QVBoxLayout;
    auto* rightCol = new QVBoxLayout;
    for (int gi = 0; gi < REG_GROUP_COUNT; ++gi) {
        auto* box = createRegGroup(s_regGroups[gi], m_unifiedRegs);
        if (gi < 3) leftCol->addWidget(box);
        else        rightCol->addWidget(box);
    }
    hLayout->addLayout(leftCol);
    hLayout->addLayout(rightCol);
    mainLayout->addLayout(hLayout);
    mainLayout->addStretch();
    scroll->setWidget(container);

    connect(loadBtn, &QPushButton::clicked, this, [this]() {
        if (!m_db.isOpen()) { QMessageBox::warning(this, "提示", "请先打开数据库"); return; }
        quint32 regs[REG_COUNT];
        if (m_db.readUnifiedRegs(regs)) {
            for (int i = 0; i < REG_COUNT; ++i)
                m_unifiedRegs[i]->setText(
                    QString("%1").arg(regs[i], 8, 16, QChar('0')).toUpper());
            appendLog("统一寄存器已从数据库加载", false);
        }
    });

    connect(saveBtn, &QPushButton::clicked, this, [this]() {
        if (!m_db.isOpen()) { QMessageBox::warning(this, "提示", "请先打开数据库"); return; }
        quint32 regs[REG_COUNT];
        for (int i = 0; i < REG_COUNT; ++i) {
            bool ok;
            regs[i] = m_unifiedRegs[i]->text().toUInt(&ok, 16);
            if (!ok) regs[i] = 0;
        }
        if (m_db.writeUnifiedRegs(regs))
            appendLog("统一寄存器已保存到数据库", false);
    });

    return scroll;
}

// ============================================================
// Page3: 指定芯片寄存器
// ============================================================
QWidget* MainWindow::createPage3()
{
    auto* scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);

    auto* container = new QWidget;
    auto* mainLayout = new QVBoxLayout(container);
    mainLayout->setSpacing(6);
    mainLayout->setContentsMargins(4, 4, 4, 4);

    // 芯片坐标 + 按钮
    auto* topLayout = new QHBoxLayout;
    topLayout->addWidget(new QLabel("芯片 X:"));
    m_page3ChipX = new QSpinBox; m_page3ChipX->setRange(0, 4095);
    topLayout->addWidget(m_page3ChipX);
    topLayout->addWidget(new QLabel("Y:"));
    m_page3ChipY = new QSpinBox; m_page3ChipY->setRange(0, 4095);
    topLayout->addWidget(m_page3ChipY);
    auto* loadBtn = new QPushButton("📥 加载");
    auto* saveBtn = new QPushButton("💾 保存");
    topLayout->addWidget(loadBtn);
    topLayout->addWidget(saveBtn);
    topLayout->addStretch();
    mainLayout->addLayout(topLayout);

    // 寄存器分组: 左3 右3 竖排
    auto* hLayout = new QHBoxLayout;
    auto* leftCol = new QVBoxLayout;
    auto* rightCol = new QVBoxLayout;
    for (int gi = 0; gi < REG_GROUP_COUNT; ++gi) {
        auto* box = createRegGroup(s_regGroups[gi], m_chipRegs);
        if (gi < 3) leftCol->addWidget(box);
        else        rightCol->addWidget(box);
    }
    hLayout->addLayout(leftCol);
    hLayout->addLayout(rightCol);
    mainLayout->addLayout(hLayout);
    mainLayout->addStretch();
    scroll->setWidget(container);

    connect(loadBtn, &QPushButton::clicked, this, [this]() {
        if (!m_db.isOpen()) { QMessageBox::warning(this, "提示", "请先打开数据库"); return; }
        int cx = m_page3ChipX->value(), cy = m_page3ChipY->value();
        quint32 regs[REG_COUNT];
        if (m_db.readChipRegs(cx, cy, regs)) {
            for (int i = 0; i < REG_COUNT; ++i)
                m_chipRegs[i]->setText(
                    QString("%1").arg(regs[i], 8, 16, QChar('0')).toUpper());
            appendLog(QString("芯片(%1,%2)寄存器已加载").arg(cx).arg(cy), false);
        } else {
            QMessageBox::warning(this, "提示", "未找到该芯片的寄存器数据");
        }
    });

    connect(saveBtn, &QPushButton::clicked, this, [this]() {
        if (!m_db.isOpen()) { QMessageBox::warning(this, "提示", "请先打开数据库"); return; }
        int cx = m_page3ChipX->value(), cy = m_page3ChipY->value();
        quint32 regs[REG_COUNT];
        for (int i = 0; i < REG_COUNT; ++i) {
            bool ok;
            regs[i] = m_chipRegs[i]->text().toUInt(&ok, 16);
            if (!ok) regs[i] = 0;
        }
        if (m_db.writeChipRegs(cx, cy, regs))
            appendLog(QString("芯片(%1,%2)寄存器已保存").arg(cx).arg(cy), false);
    });

    return scroll;
}
// ============================================================
// Page4: VM参数
// ============================================================
QWidget* MainWindow::createPage4()
{
    auto* w = new QWidget;
    auto* mainLayout = new QVBoxLayout(w);
    mainLayout->setSpacing(6);
    mainLayout->setContentsMargins(8, 8, 8, 8);

    // 芯片坐标 + 按钮
    auto* topLayout = new QHBoxLayout;
    topLayout->addWidget(new QLabel("芯片 X:"));
    m_page4ChipX = new QSpinBox; m_page4ChipX->setRange(0, 4095);
    topLayout->addWidget(m_page4ChipX);
    topLayout->addWidget(new QLabel("Y:"));
    m_page4ChipY = new QSpinBox; m_page4ChipY->setRange(0, 4095);
    topLayout->addWidget(m_page4ChipY);
    auto* loadBtn = new QPushButton("📥 加载");
    auto* saveBtn = new QPushButton("💾 保存");
    topLayout->addWidget(loadBtn);
    topLayout->addWidget(saveBtn);
    topLayout->addStretch();
    mainLayout->addLayout(topLayout);

    // VM参数: 4列x4行, 每组 VMxx I:[___] Q:[___]
    auto* vmGroup = new QGroupBox("VM 参数 (16组 I/Q)");
    auto* vmGrid = new QGridLayout(vmGroup);
    vmGrid->setSpacing(4);

    for (int i = 0; i < VM_COUNT; ++i) {
        int row = i / 4;
        int colBase = (i % 4) * 5;

        auto* label = new QLabel(QString("VM%1").arg(i, 2, 10, QChar('0')));
        label->setFixedWidth(36);
        label->setAlignment(Qt::AlignCenter);
        vmGrid->addWidget(label, row, colBase);

        vmGrid->addWidget(new QLabel("I:"), row, colBase + 1);
        m_vmI[i] = new QLineEdit("256");
        m_vmI[i]->setFixedWidth(50);
        m_vmI[i]->setAlignment(Qt::AlignCenter);
        vmGrid->addWidget(m_vmI[i], row, colBase + 2);

        vmGrid->addWidget(new QLabel("Q:"), row, colBase + 3);
        m_vmQ[i] = new QLineEdit("256");
        m_vmQ[i]->setFixedWidth(50);
        m_vmQ[i]->setAlignment(Qt::AlignCenter);
        vmGrid->addWidget(m_vmQ[i], row, colBase + 4);
    }

    mainLayout->addWidget(vmGroup);
    mainLayout->addStretch();

    connect(loadBtn, &QPushButton::clicked, this, [this]() {
        if (!m_db.isOpen()) { QMessageBox::warning(this, "提示", "请先打开数据库"); return; }
        int cx = m_page4ChipX->value(), cy = m_page4ChipY->value();
        VmParams vms[VM_COUNT];
        if (m_db.readChipVm(cx, cy, vms)) {
            for (int i = 0; i < VM_COUNT; ++i) {
                m_vmI[i]->setText(QString::number(vms[i].i_val));
                m_vmQ[i]->setText(QString::number(vms[i].q_val));
            }
            appendLog(QString("芯片(%1,%2) VM参数已加载").arg(cx).arg(cy), false);
        } else {
            QMessageBox::warning(this, "提示", "未找到该芯片的VM数据");
        }
    });

    connect(saveBtn, &QPushButton::clicked, this, [this]() {
        if (!m_db.isOpen()) { QMessageBox::warning(this, "提示", "请先打开数据库"); return; }
        int cx = m_page4ChipX->value(), cy = m_page4ChipY->value();
        VmParams vms[VM_COUNT];
        for (int i = 0; i < VM_COUNT; ++i) {
            vms[i].i_val = quint16(m_vmI[i]->text().toUInt());
            vms[i].q_val = quint16(m_vmQ[i]->text().toUInt());
        }
        if (m_db.writeChipVm(cx, cy, vms))
            appendLog(QString("芯片(%1,%2) VM参数已保存").arg(cx).arg(cy), false);
    });

    return w;
}

// ============================================================
// 辅助
// ============================================================
void MainWindow::updateSendLog(const QByteArray& frame)
{
    QString text;
    auto* p = reinterpret_cast<const quint8*>(frame.constData());
    for (int i = 0; i < frame.size(); ++i) {
        if (i > 0) {
            if (i % 16 == 0) text += "\n";
            else text += " ";
        }
        text += QString("%1").arg(p[i], 2, 16, QChar('0')).toUpper();
    }
    m_logSend->append(text);
}

void MainWindow::appendLog(const QString& text, bool isSend)
{
    auto& edit = isSend ? *m_logSend : *m_logRecv;
    QString ts = QTime::currentTime().toString("HH:mm:ss.zzz");
    edit.append(ts + " " + text);
}
