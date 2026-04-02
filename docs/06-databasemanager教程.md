# 06 — databasemanager 教程（数据库操作，v1.0 原版）

## 这个模块是干什么的？

`DatabaseManager` 封装了 SQLite 数据库操作：
- 打开/关闭数据库文件
- 创建新数据库（含4张表结构和默认数据）
- 读写统一寄存器、指定芯片寄存器、VM 参数

**设计目标：** 上层只调用 `readChipRegs(x, y, regs)` / `writeChipRegs(x, y, regs)`，不需要写 SQL。

---

## Qt SQL 基础

### 用到的 Qt 类

| 类 | 作用 | 头文件 |
|----|------|--------|
| `QSqlDatabase` | 数据库连接 | `<QSqlDatabase>` |
| `QSqlQuery` | 执行 SQL 语句 | `<QSqlQuery>` |
| `QSqlError` | 错误信息 | `<QSqlError>` |

### SQLite 是什么？

文件型数据库，整个库就是一个 `.db` 文件。不需要安装服务器。Qt 通过 `QSQLITE` 驱动内置支持。

---

## 数据库表结构（v1.0 版本）

### table1_scales — 阵列参数
```sql
CREATE TABLE table1_scales (numLine INTEGER, numCol INTEGER);
-- 只有一行: (4, 4) 或 (64, 64) 等
```

### table2_reg_all — 统一寄存器（所有芯片共用）
```sql
CREATE TABLE table2_reg_all (
    id INTEGER PRIMARY KEY,
    R0 TEXT, R1 TEXT, R2 TEXT, ..., R70 TEXT   -- 71列
);
-- 只有一行 id=1
```

列名是 `R0, R1, R2, ... R70`（按索引编号）。

### table3_reg_specified — 指定芯片寄存器
```sql
CREATE TABLE table3_reg_specified (
    coordinates TEXT PRIMARY KEY,   -- 格式: "x,y" 如 "0,0", "1,0"
    R0 TEXT, R1 TEXT, ... R70 TEXT  -- 71列
);
-- 每个芯片一行，主键是坐标字符串
```

### table4_OC3_AMPA_I_Q — VM参数
```sql
CREATE TABLE table4_OC3_AMPA_I_Q (
    coordinates TEXT PRIMARY KEY,       -- "x,y"
    VM00_I INTEGER, VM00_Q INTEGER,    -- 每个VM只有I和Q两列
    VM01_I INTEGER, VM01_Q INTEGER,
    ...                                 -- 16组 × 2列 = 32列
);
```

**注意：** v1.0 的表结构比较简单。VM 只存 I/Q 值，没有 A0、theta 等字段。后续版本为了兼容 VS 数据库做了扩展。

---

## 头文件 (databasemanager.h) 详解

### 公共接口

```cpp
// 数据库管理
bool open(const QString& path);     // 打开已有数据库
void close();                       // 关闭数据库
bool isOpen() const;                // 是否已打开
bool create(...);                   // 创建新数据库（建表+填默认数据）

// 读写
bool readScales(int& numLine, int& numCol);
bool readUnifiedRegs(quint32 regs[REG_COUNT]);
bool writeUnifiedRegs(const quint32 regs[REG_COUNT]);
bool readChipRegs(int chipX, int chipY, quint32 regs[REG_COUNT]);
bool writeChipRegs(int chipX, int chipY, const quint32 regs[REG_COUNT]);
bool readChipVm(int chipX, int chipY, VmParams vms[VM_COUNT]);
bool writeChipVm(int chipX, int chipY, const VmParams vms[VM_COUNT]);
```

所有读写函数返回 `bool`：成功返回 `true`，失败返回 `false`。

### 信号

```cpp
signals:
    void opened();              // 数据库成功打开
    void closed();              // 数据库已关闭
    void error(const QString& msg);  // 出错了
```

---

## 实现文件 (databasemanager.cpp) 详解

### open — 打开数据库

```cpp
bool DatabaseManager::open(const QString& path)
{
    close();  // 先关旧的

    m_db = QSqlDatabase::addDatabase("QSQLITE", "bokongr");
    //                驱动类型          连接名（唯一）

    m_db.setDatabaseName(path);  // 设置文件路径

    if (!m_db.open()) {
        emit error(m_db.lastError().text());  // 失败时发出 error 信号
        return false;
    }
    emit opened();  // 成功时发出 opened 信号
    return true;
}
```

**`addDatabase` 第二个参数** — 连接名。如果同时打开多个数据库，每个需要不同的名字。

### close — 关闭数据库

```cpp
void DatabaseManager::close()
{
    if (m_db.isOpen()) {
        m_db.close();
        emit closed();
    }
    m_filePath.clear();
    if (!m_db.connectionName().isEmpty()) {
        QSqlDatabase::removeDatabase(m_db.connectionName());
        // 必须 removeDatabase！否则资源泄漏
    }
}
```

**重要顺序：** 先 `close()` 再 `removeDatabase()`，否则 Qt 会警告。

### create — 创建新数据库（重点函数）

```cpp
bool DatabaseManager::create(const QString& path, int numLine, int numCol,
                             int thetaX0, int thetaY0)
{
    if (!open(path)) return false;
    QSqlQuery q(m_db);  // 用当前连接创建查询对象
```

#### table1：阵列参数

```cpp
    q.exec("CREATE TABLE IF NOT EXISTS table1_scales ("
           "numLine INTEGER, numCol INTEGER)");
    q.exec("DELETE FROM table1_scales");     // 清空旧数据
    q.prepare("INSERT INTO table1_scales VALUES (?, ?)");
    q.addBindValue(numLine);
    q.addBindValue(numCol);
    q.exec();
```

**`prepare()` + `addBindValue()`** — 参数化查询。`?` 是占位符，`addBindValue()` 按顺序绑定值。防止 SQL 注入。

#### table2：统一寄存器

```cpp
    // 动态拼接建表 SQL
    QString sql2 = "CREATE TABLE IF NOT EXISTS table2_reg_all (id INTEGER PRIMARY KEY";
    for (int i = 0; i < REG_COUNT; ++i)
        sql2 += QString(", R%1 TEXT").arg(i);
    // 生成: "CREATE TABLE ... (id INTEGER PRIMARY KEY, R0 TEXT, R1 TEXT, ...)"
    sql2 += ")";
    q.exec(sql2);

    // 插入默认行（所有寄存器=00000000）
    QString sql2i = "INSERT INTO table2_reg_all VALUES (1";
    for (int i = 0; i < REG_COUNT; ++i)
        sql2i += ", '00000000'";
    sql2i += ")";
    q.exec(sql2i);
```

**`QString::arg()`** — Qt 的字符串格式化：
```cpp
QString("R%1").arg(5)   // → "R5"
QString("R%1").arg(20)  // → "R20"
```

#### table3：每个芯片一行

```cpp
    for (int y = 0; y < numLine; ++y) {
        for (int x = 0; x < numCol; ++x) {
            QString coords = QString("%1,%2").arg(x).arg(y);
            //                        ↑ 格式: "0,0" "1,0" "0,1" ...
            QString sql3i = QString(
                "INSERT INTO table3_reg_specified VALUES ('%1'").arg(coords);
            for (int i = 0; i < REG_COUNT; ++i)
                sql3i += ", '00000000'";
            sql3i += ")";
            q.exec(sql3i);
        }
    }
```

4×4 阵列 → 插入16行，64×64 → 插入4096行。

#### table4：VM 参数

```cpp
    QString sql4 = "CREATE TABLE IF NOT EXISTS table4_OC3_AMPA_I_Q ("
                    "coordinates TEXT PRIMARY KEY";
    for (int i = 0; i < VM_COUNT; ++i)
        sql4 += QString(", VM%1_I INTEGER, VM%1_Q INTEGER")
                    .arg(i, 2, 10, QChar('0'));
    //           ↑ 宽度2位, 十进制, 补'0'
    // 生成: "VM00_I INTEGER, VM00_Q INTEGER, VM01_I INTEGER, ..."
    sql4 += ")";
    q.exec(sql4);
```

**`QString::arg(value, width, base, fillChar)`：**
```cpp
QString("%1").arg(3, 2, 10, QChar('0'))  // → "03"
QString("%1").arg(15, 2, 10, QChar('0')) // → "15"
```

### readChipRegs — 读取指定芯片寄存器

```cpp
bool DatabaseManager::readChipRegs(int chipX, int chipY, quint32 regs[REG_COUNT])
{
    if (!m_db.isOpen()) return false;
    QSqlQuery q(m_db);
    q.prepare("SELECT * FROM table3_reg_specified WHERE coordinates=?");
    q.addBindValue(QString("%1,%2").arg(chipX).arg(chipY));
    //           ↑ 拼成 "0,0" 格式匹配数据库中的 coordinates 列
    if (!q.exec() || !q.next()) return false;
    //           ↑ q.next() 移到第一行，没有行则返回 false
    for (int i = 0; i < REG_COUNT; ++i)
        regs[i] = quint32(q.value(i + 1).toUInt());
    //           value(0)=coordinates, value(1)=R0, value(2)=R1, ...
    return true;
}
```

**`q.value(colIndex)`** — 获取当前行第 colIndex 列的值，返回 `QVariant`（万能类型）。
**`.toUInt()`** — QVariant 转 unsigned int。

### writeChipRegs — 写入芯片寄存器

```cpp
bool DatabaseManager::writeChipRegs(int chipX, int chipY, const quint32 regs[REG_COUNT])
{
    // 动态生成 UPDATE 语句
    QString sql = "UPDATE table3_reg_specified SET ";
    for (int i = 0; i < REG_COUNT; ++i) {
        if (i > 0) sql += ", ";
        sql += QString("R%1=?").arg(i);
    }
    // 生成: "UPDATE table3_reg_specified SET R0=?, R1=?, ... R70=?"
    sql += " WHERE coordinates=?";
    //                                        ↑ 按 coordinates 匹配行

    q.prepare(sql);
    for (int i = 0; i < REG_COUNT; ++i)
        q.addBindValue(QString("%1").arg(regs[i], 8, 16, QChar('0')).toUpper());
        //  格式化为8位十六进制: 0xA0A0A0A0 → "A0A0A0A0"
    q.addBindValue(QString("%1,%2").arg(chipX).arg(chipY));
    return q.exec();
}
```

### readChipVm / writeChipVm — VM 参数读写

```cpp
// 读: table4 列顺序: coordinates(0), VM00_I(1), VM00_Q(2), VM01_I(3), ...
for (int i = 0; i < VM_COUNT; ++i) {
    vms[i].i_val = quint16(q.value(i * 2 + 1).toInt());  // I 值
    vms[i].q_val = quint16(q.value(i * 2 + 2).toInt());  // Q 值
}
```

每个 VM 在数据库中占 2 列（I 和 Q），按 `i*2+1` 和 `i*2+2` 定位。

---

## QSqlQuery 使用模式总结

### 模式1：直接执行
```cpp
q.exec("SELECT * FROM table1_scales");
```

### 模式2：参数化查询（推荐）
```cpp
q.prepare("SELECT * FROM table WHERE coordinates=?");
q.addBindValue("0,0");
q.exec();
while (q.next()) {
    int val = q.value(1).toInt();
}
```

### 模式3：动态 SQL
```cpp
QString sql = "UPDATE table SET ";
sql += "R0=?, R1=? WHERE coordinates=?";
q.prepare(sql);
q.addBindValue("A0A0A0A0");
q.addBindValue("00000000");
q.addBindValue("0,0");
q.exec();
```
