# 05 — netclient 教程（TCP 网络通信）

## 这个模块是干什么的？

`NetClient` 封装了 TCP 客户端功能，负责与 FPGA 之间的网络通信。

**设计目标：** 上层（mainwindow）只需要调用 `send()` 发数据，通过信号 `dataReceived()` 收数据，不用管底层 TCP 细节。

---

## Qt 网络编程基础

### QTcpSocket 是什么？

`QTcpSocket` 是 Qt 提供的 TCP 客户端类，继承自 `QAbstractSocket`。

核心能力：
- **connectToHost()** — 连接服务器
- **write()** — 发送数据
- **readAll()** — 读取所有可用数据
- **信号机制** — 连接成功、断开、有数据可读、出错时自动发信号

### Qt 网络是异步的

传统网络编程（如 Windows Sockets）常用阻塞模式：调用 `recv()` 后线程卡住，直到有数据。

Qt 用**异步+信号槽**模式：
```
调用 connectToHost() → 立即返回
       ↓（后台自动处理TCP握手）
    连接成功 → 发出 connected() 信号 → 你的槽函数被调用
       ↓
    有数据到达 → 发出 readyRead() 信号 → 你的槽函数被调用
```

**好处：** 不阻塞 UI 线程，界面始终流畅。

---

## 头文件 (netclient.h) 详解

### 类声明

```cpp
class NetClient : public QObject {
    Q_OBJECT
```

- `NetClient` 继承自 `QObject`（Qt 所有类的基类）
- `Q_OBJECT` 宏 — **必须写！** 它让 Qt 的元对象系统为这个类生成额外代码（支持信号槽、`tr()` 翻译等）
- 没有 `public QObject` 的类不能使用信号槽

### 公共接口

```cpp
public:
    explicit NetClient(QObject* parent = nullptr);
    void connectTo(const QString& ip, quint16 port);
    void disconnect();
    bool isConnected() const;
    void send(const QByteArray& data);
```

**`explicit`** — 禁止隐式转换。比如防止 `NetClient client = someQObject;` 这种写法。

**`const` 后缀** — `isConnected() const` 表示这个函数不会修改对象的成员变量。

### 信号

```cpp
signals:
    void connected();
    void disconnected();
    void errorOccurred(const QString& msg);
    void dataReceived(const QByteArray& data);
```

**信号（signal）的特点：**
- 只有声明，没有实现（Qt 的 moc 工具会生成实现）
- 用 `emit` 关键字发射：`emit connected();`
- 可以连接到任意多个槽函数
- 返回值永远是 `void`

### 私有槽

```cpp
private slots:
    void onConnected();
    void onDisconnected();
    void onReadyRead();
    void onError(QAbstractSocket::SocketError err);
```

**私有槽** — 只在类内部使用，响应 QTcpSocket 的信号。

### 成员变量

```cpp
private:
    QTcpSocket* m_socket;
```

只持有一个 QTcpSocket 指针。`m_` 前缀是 Qt 的命名惯例，表示成员变量。

---

## 实现文件 (netclient.cpp) 详解

### 构造函数

```cpp
NetClient::NetClient(QObject* parent)
    : QObject(parent)
    , m_socket(new QTcpSocket(this))
{
    connect(m_socket, &QTcpSocket::connected,
            this, &NetClient::onConnected);
    connect(m_socket, &QTcpSocket::disconnected,
            this, &NetClient::onDisconnected);
    connect(m_socket, &QTcpSocket::readyRead,
            this, &NetClient::onReadyRead);
    connect(m_socket, &QTcpSocket::errorOccurred,
            this, &NetClient::onError);
}
```

**`new QTcpSocket(this)`** — `this` 作为 parent。Qt 的**父子对象树**机制：当 parent 被销毁时，所有 children 自动销毁。不需要手动 `delete m_socket`。

**信号槽连接（新语法）：**
```cpp
connect(发送者, &发送者类::信号名,
        接收者, &接收者类::槽名);
```

这是 Qt5 引入的**函数指针语法**，比旧的 `SIGNAL()/SLOT()` 宏语法更安全（编译期检查）。

这里把 QTcpSocket 的4个信号连接到自己的4个私有槽。

### connectTo — 连接服务器

```cpp
void NetClient::connectTo(const QString& ip, quint16 port)
{
    m_socket->abort();   // 如果有旧连接，先强制断开
    m_socket->connectToHost(ip, port);  // 发起TCP连接（非阻塞）
}
```

**`abort()`** — 立即中止当前连接，丢弃未发送的数据。比 `disconnectFromHost()` 更暴力但更快。

**`connectToHost()`** — 非阻塞调用。发出后立即返回，连接在后台进行。成功后 `connected()` 信号会触发。

### disconnect — 断开连接

```cpp
void NetClient::disconnect()
{
    m_socket->abort();
}
```

### isConnected — 查询连接状态

```cpp
bool NetClient::isConnected() const
{
    return m_socket->state() == QAbstractSocket::ConnectedState;
}
```

`QTcpSocket` 有多种状态：UnconnectedState、HostLookupState、ConnectingState、ConnectedState 等。我们只关心是否已连接。

### send — 发送数据

```cpp
void NetClient::send(const QByteArray& data)
{
    if (isConnected()) {
        m_socket->write(data);  // 写入发送缓冲区
        m_socket->flush();      // 立即发送（不等缓冲区满）
    }
}
```

**`write()`** — 把数据写入 Qt 的发送缓冲区。不保证立即发到网络上。

**`flush()`** — 强制把缓冲区里的数据立即发送出去。对于实时控制场景很重要（不能等缓冲区满才发）。

### 私有槽 — 转发信号

```cpp
void NetClient::onConnected()
{
    emit connected();  // 转发：QTcpSocket连上了 → 通知外部
}

void NetClient::onReadyRead()
{
    emit dataReceived(m_socket->readAll());
    // readAll() 读取缓冲区中所有可用数据
    // 一次性读完，用信号把数据传给上层
}
```

**为什么要转发？** 因为上层不应该直接访问 `m_socket`。NetClient 提供自己的信号接口，隐藏内部实现。

```cpp
void NetClient::onError(QAbstractSocket::SocketError err)
{
    Q_UNUSED(err)  // 不使用 err 参数，避免编译器警告
    emit errorOccurred(m_socket->errorString());
    // errorString() 把错误码转成人能读懂的字符串
}
```

**`Q_UNUSED`** — 告诉编译器"我知道这个参数没用，别报警告"。比删掉参数名更好（保持接口一致性）。

---

## 数据流转图

```
MainWindow                NetClient              网络/FPGA
    |                         |                      |
    |-- send(data) ---------->|                      |
    |                         |-- write() + flush() ->|-- TCP -->
    |                         |                      |
    |                         |<-- readyRead() 信号 --|<-- TCP <--
    |                         |                      |
    |<-- dataReceived() 信号 --|                      |
    |                         |                      |
    └─ 处理接收到的数据        |                      |
```

---

## 初学者常见问题

**Q: 为什么不直接在 MainWindow 里用 QTcpSocket？**
A: 可以，但不推荐。封装成 NetClient 后：
1. 网络逻辑集中在一处，好维护
2. 如果以后换成 UDP 或串口，只改 NetClient，不用改界面
3. 可以在多个项目中复用

**Q: 如果数据很大，一次 readAll() 读不完怎么办？**
A: 本项目的帧是固定 352 字节，一次 TCP 包通常能收到完整帧。如果帧很大或网络不稳定，需要自己"攒"数据（在缓冲区中累积，直到凑够一帧再处理）。V1.0 没有做这个，后续可以改进。

**Q: `flush()` 是必须的吗？**
A: 不一定。Qt 底层通常会在事件循环中自动发送缓冲数据。但对于控制类应用，`flush()` 确保数据立即发出，减少延迟。
