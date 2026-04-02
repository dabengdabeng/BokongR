#ifndef DATABASEMANAGER_H
#define DATABASEMANAGER_H

#include <QObject>
#include <QSqlDatabase>
#include "core/defs.h"

class DatabaseManager : public QObject {
    Q_OBJECT
public:
    explicit DatabaseManager(QObject* parent = nullptr);
    ~DatabaseManager();

    bool open(const QString& path);
    void close();
    bool isOpen() const;
    QString filePath() const;

    // 创建新数据库（含默认表结构和数据）
    bool create(const QString& path, int numLine, int numCol,
                int thetaX0, int thetaY0);

    // 表1: 阵列参数
    bool readScales(int& numLine, int& numCol);

    // 表2: 统一寄存器
    bool readUnifiedRegs(quint32 regs[REG_COUNT]);
    bool writeUnifiedRegs(const quint32 regs[REG_COUNT]);

    // 表3: 指定芯片寄存器
    bool readChipRegs(int chipX, int chipY, quint32 regs[REG_COUNT]);
    bool writeChipRegs(int chipX, int chipY, const quint32 regs[REG_COUNT]);

    // 表4: VM参数
    bool readChipVm(int chipX, int chipY, VmParams vms[VM_COUNT]);
    bool writeChipVm(int chipX, int chipY, const VmParams vms[VM_COUNT]);

signals:
    void opened();
    void closed();
    void error(const QString& msg);

private:
    QSqlDatabase m_db;
    QString m_filePath;
};

#endif // DATABASEMANAGER_H
