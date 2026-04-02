#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QDockWidget>
#include <QTabWidget>
#include <QTextEdit>
#include <QLineEdit>
#include <QSpinBox>
#include <QLabel>
#include <QPushButton>
#include <QRadioButton>
#include <QButtonGroup>
#include "core/defs.h"
#include "network/netclient.h"
#include "database/databasemanager.h"

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);

private slots:
    void onConnect();
    void onDisconnect();
    void onSocketConnected();
    void onSocketError(const QString& err);
    void onDataReceived(const QByteArray& data);

private:
    void setupToolbar();
    void setupLayout();
    void setupStyle();
    QWidget* createControlPanel();
    QWidget* createPage2();
    QWidget* createPage3();
    QWidget* createPage4();

    void updateSendLog(const QByteArray& frame);
    void appendLog(const QString& text, bool isSend);

    // 网络
    NetClient m_netClient;

    // 数据库
    DatabaseManager m_db;

    // 时序模式
    quint8 m_timingMode = E48_MODE2;

    // 工具栏控件
    QLineEdit*   m_ipEdit        = nullptr;
    QSpinBox*    m_portSpin      = nullptr;
    QPushButton* m_connectBtn    = nullptr;
    QPushButton* m_disconnectBtn = nullptr;
    QLineEdit*   m_intervalEdit  = nullptr;
    QLabel*      m_statusLabel   = nullptr;

    // 参数控件
    QLineEdit* m_pathEdit  = nullptr;
    QLineEdit* m_lineEdit  = nullptr;
    QLineEdit* m_colEdit   = nullptr;
    QLineEdit* m_chipXEdit = nullptr;
    QLineEdit* m_chipYEdit = nullptr;

    // 日志
    QTextEdit* m_logSend = nullptr;
    QTextEdit* m_logRecv = nullptr;

    // OC按钮
    QPushButton* m_ocBtns[6] = {};

    // Page2: 统一寄存器
    QLineEdit* m_unifiedRegs[REG_COUNT] = {};

    // Page3: 指定芯片寄存器
    QLineEdit* m_chipRegs[REG_COUNT] = {};
    QSpinBox*  m_page3ChipX = nullptr;
    QSpinBox*  m_page3ChipY = nullptr;

    // Page4: VM参数
    QLineEdit* m_vmI[VM_COUNT] = {};
    QLineEdit* m_vmQ[VM_COUNT] = {};
    QSpinBox*  m_page4ChipX = nullptr;
    QSpinBox*  m_page4ChipY = nullptr;
};

#endif // MAINWINDOW_H
