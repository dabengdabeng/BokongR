#include "databasemanager.h"
#include <QSqlQuery>
#include <QSqlError>
#include <QFileInfo>
#include <QMessageBox>
#include <cstring>

DatabaseManager::DatabaseManager(QObject* parent)
    : QObject(parent)
{
}

DatabaseManager::~DatabaseManager()
{
    close();
}

bool DatabaseManager::open(const QString& path)
{
    close();
    m_filePath = path;
    m_db = QSqlDatabase::addDatabase("QSQLITE", "bokongr");
    m_db.setDatabaseName(path);
    if (!m_db.open()) {
        emit error(m_db.lastError().text());
        return false;
    }
    emit opened();
    return true;
}

void DatabaseManager::close()
{
    if (m_db.isOpen()) {
        m_db.close();
        emit closed();
    }
    m_filePath.clear();
    // 移除连接以便重新打开
    if (m_db.connectionName().isEmpty() == false) {
        QSqlDatabase::removeDatabase(m_db.connectionName());
    }
}

bool DatabaseManager::isOpen() const
{
    return m_db.isOpen();
}

QString DatabaseManager::filePath() const
{
    return m_filePath;
}

bool DatabaseManager::create(const QString& path, int numLine, int numCol,
                             int thetaX0, int thetaY0)
{
    if (!open(path)) return false;

    QSqlQuery q(m_db);

    // 表1: 阵列参数
    q.exec("CREATE TABLE IF NOT EXISTS table1_scales ("
           "numLine INTEGER, numCol INTEGER)");
    q.exec("DELETE FROM table1_scales");
    q.prepare("INSERT INTO table1_scales VALUES (?, ?)");
    q.addBindValue(numLine);
    q.addBindValue(numCol);
    if (!q.exec()) { emit error(q.lastError().text()); return false; }

    // 表2: 统一寄存器 (71个寄存器列)
    QString sql2 = "CREATE TABLE IF NOT EXISTS table2_reg_all (id INTEGER PRIMARY KEY";
    for (int i = 0; i < REG_COUNT; ++i)
        sql2 += QString(", R%1 TEXT").arg(i);
    sql2 += ")";
    q.exec(sql2);

    // 插入默认行
    QString sql2i = "INSERT INTO table2_reg_all VALUES (1";
    for (int i = 0; i < REG_COUNT; ++i)
        sql2i += ", '00000000'";
    sql2i += ")";
    q.exec(sql2i);

    // 表3: 指定芯片寄存器 (每芯片一行)
    QString sql3 = "CREATE TABLE IF NOT EXISTS table3_reg_specified ("
                   "coordinates TEXT PRIMARY KEY";
    for (int i = 0; i < REG_COUNT; ++i)
        sql3 += QString(", R%1 TEXT").arg(i);
    sql3 += ")";
    q.exec(sql3);

    // 为每个芯片插入默认行
    for (int y = 0; y < numLine; ++y) {
        for (int x = 0; x < numCol; ++x) {
            QString coords = QString("%1,%2").arg(x).arg(y);
            QString sql3i = QString("INSERT INTO table3_reg_specified VALUES ('%1'").arg(coords);
            for (int i = 0; i < REG_COUNT; ++i)
                sql3i += ", '00000000'";
            sql3i += ")";
            q.exec(sql3i);
        }
    }

    // 表4: VM参数 (每芯片一行, 16个VM)
    QString sql4 = "CREATE TABLE IF NOT EXISTS table4_OC3_AMPA_I_Q ("
                    "coordinates TEXT PRIMARY KEY";
    for (int i = 0; i < VM_COUNT; ++i)
        sql4 += QString(", VM%1_I INTEGER, VM%1_Q INTEGER").arg(i, 2, 10, QChar('0'));
    sql4 += ")";
    q.exec(sql4);

    for (int y = 0; y < numLine; ++y) {
        for (int x = 0; x < numCol; ++x) {
            QString coords = QString("%1,%2").arg(x).arg(y);
            QString sql4i = QString("INSERT INTO table4_OC3_AMPA_I_Q VALUES ('%1'").arg(coords);
            for (int i = 0; i < VM_COUNT; ++i)
                sql4i += ", 256, 256";  // 默认I/Q值
            sql4i += ")";
            q.exec(sql4i);
        }
    }

    return true;
}

bool DatabaseManager::readScales(int& numLine, int& numCol)
{
    if (!m_db.isOpen()) return false;
    QSqlQuery q(m_db);
    if (!q.exec("SELECT numLine, numCol FROM table1_scales LIMIT 1"))
        return false;
    if (!q.next()) return false;
    numLine = q.value(0).toInt();
    numCol  = q.value(1).toInt();
    return true;
}

bool DatabaseManager::readUnifiedRegs(quint32 regs[REG_COUNT])
{
    if (!m_db.isOpen()) return false;
    QSqlQuery q(m_db);
    if (!q.exec("SELECT * FROM table2_reg_all LIMIT 1"))
        return false;
    if (!q.next()) return false;
    for (int i = 0; i < REG_COUNT; ++i)
        regs[i] = quint32(q.value(i + 1).toUInt());
    return true;
}

bool DatabaseManager::writeUnifiedRegs(const quint32 regs[REG_COUNT])
{
    if (!m_db.isOpen()) return false;
    QSqlQuery q(m_db);
    QString sql = "UPDATE table2_reg_all SET ";
    for (int i = 0; i < REG_COUNT; ++i) {
        if (i > 0) sql += ", ";
        sql += QString("R%1=?").arg(i);
    }
    sql += " WHERE id=1";
    if (!q.prepare(sql)) return false;
    for (int i = 0; i < REG_COUNT; ++i)
        q.addBindValue(QString("%1").arg(regs[i], 8, 16, QChar('0')).toUpper());
    return q.exec();
}

bool DatabaseManager::readChipRegs(int chipX, int chipY, quint32 regs[REG_COUNT])
{
    if (!m_db.isOpen()) return false;
    QSqlQuery q(m_db);
    q.prepare("SELECT * FROM table3_reg_specified WHERE coordinates=?");
    q.addBindValue(QString("%1,%2").arg(chipX).arg(chipY));
    if (!q.exec() || !q.next()) return false;
    for (int i = 0; i < REG_COUNT; ++i)
        regs[i] = quint32(q.value(i + 1).toUInt());
    return true;
}

bool DatabaseManager::writeChipRegs(int chipX, int chipY, const quint32 regs[REG_COUNT])
{
    if (!m_db.isOpen()) return false;
    QSqlQuery q(m_db);
    QString sql = "UPDATE table3_reg_specified SET ";
    for (int i = 0; i < REG_COUNT; ++i) {
        if (i > 0) sql += ", ";
        sql += QString("R%1=?").arg(i);
    }
    sql += " WHERE coordinates=?";
    if (!q.prepare(sql)) return false;
    for (int i = 0; i < REG_COUNT; ++i)
        q.addBindValue(QString("%1").arg(regs[i], 8, 16, QChar('0')).toUpper());
    q.addBindValue(QString("%1,%2").arg(chipX).arg(chipY));
    return q.exec();
}

bool DatabaseManager::readChipVm(int chipX, int chipY, VmParams vms[VM_COUNT])
{
    if (!m_db.isOpen()) return false;
    QSqlQuery q(m_db);
    q.prepare("SELECT * FROM table4_OC3_AMPA_I_Q WHERE coordinates=?");
    q.addBindValue(QString("%1,%2").arg(chipX).arg(chipY));
    if (!q.exec() || !q.next()) return false;
    for (int i = 0; i < VM_COUNT; ++i) {
        vms[i].i_val = quint16(q.value(i * 2 + 1).toInt());
        vms[i].q_val = quint16(q.value(i * 2 + 2).toInt());
    }
    return true;
}

bool DatabaseManager::writeChipVm(int chipX, int chipY, const VmParams vms[VM_COUNT])
{
    if (!m_db.isOpen()) return false;
    QSqlQuery q(m_db);
    QString sql = "UPDATE table4_OC3_AMPA_I_Q SET ";
    for (int i = 0; i < VM_COUNT; ++i) {
        if (i > 0) sql += ", ";
        sql += QString("VM%1_I=?, VM%1_Q=?").arg(i, 2, 10, QChar('0'));
    }
    sql += " WHERE coordinates=?";
    if (!q.prepare(sql)) return false;
    for (int i = 0; i < VM_COUNT; ++i) {
        q.addBindValue(int(vms[i].i_val));
        q.addBindValue(int(vms[i].q_val));
    }
    q.addBindValue(QString("%1,%2").arg(chipX).arg(chipY));
    return q.exec();
}
