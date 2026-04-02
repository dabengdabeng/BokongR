# 02 — main.cpp 教程

## 完整代码

```cpp
#include <QApplication>
#include "ui/mainwindow.h"

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);

    MainWindow w;
    w.show();

    return app.exec();
}
```

只有 10 行，但每一行都很重要。

---

## 逐行解读

### `#include <QApplication>`

`QApplication` 是 Qt GUI 程序的**核心管理类**。每个 Qt 桌面程序有且只有一个 QApplication 实例，它负责：

- 初始化 Qt 内部资源（字体、颜色、显示等）
- 管理事件循环（鼠标点击、键盘输入、定时器等都通过事件循环分发）
- 管理全局设置（应用风格、调色板等）

**没有 QApplication，任何 Qt 控件都无法工作。**

### `#include "ui/mainwindow.h"`

引入我们自己写的主窗口类。用双引号 `""` 而不是尖括号 `<>`，因为这是我们项目的头文件，不是系统库。

### `int main(int argc, char* argv[])`

标准 C/C++ 程序入口。
- `argc` — 命令行参数个数
- `argv` — 命令行参数数组（字符串）
- Qt 的 QApplication 需要这两个参数来处理 Qt 特有的命令行选项（如 `-style Fusion`）

### `QApplication app(argc, argv);`

创建 QApplication 对象。注意：
- 必须在创建任何 Qt 控件**之前**创建
- 它会接管 argc/argv，处理 Qt 相关的命令行参数后移除它们
- 变量名叫 `app`，这是惯例

### `MainWindow w;`

创建我们的主窗口对象。这时 MainWindow 的构造函数会被调用，里面会：
- 创建所有 UI 控件（按钮、输入框等）
- 设置布局
- 连接信号槽
- 初始化网络和数据库管理器

### `w.show();`

让窗口**可见**。Qt 中创建的窗口默认是隐藏的（`hide()` 状态），必须调用 `show()` 才会在屏幕上显示出来。

### `return app.exec();`

**这是整程序最关键的一行！**

`app.exec()` 启动 Qt 的**事件循环**（Event Loop）。事件循环的工作方式：

```
┌──────────────────────────────┐
│         事件循环              │
│                              │
│  while (应用未退出) {         │
│      取出下一个事件;          │
│      分发给对应的控件处理;     │
│  }                           │
│                              │
│  鼠标点击 → QPushButton::clicked 信号 │
│  网络数据 → QTcpSocket::readyRead 信号 │
│  定时器   → QTimer::timeout 信号     │
│  关闭窗口 → QCloseEvent             │
└──────────────────────────────┘
```

`exec()` 会**阻塞在这里**，直到：
- 用户关闭了最后一个窗口
- 代码中调用了 `QApplication::quit()`

返回值是程序的退出码（0 表示正常退出）。

---

## Qt 程序的完整生命周期

```
程序启动
  ↓
main() 函数执行
  ↓
创建 QApplication (初始化 Qt 框架)
  ↓
创建 MainWindow (创建界面、连接信号槽)
  ↓
调用 show() (窗口显示在屏幕上)
  ↓
调用 app.exec() (进入事件循环，等待用户操作)
  ↓
用户操作 → 产生事件 → 分发给对应控件 → 执行槽函数
  ↓
用户关闭窗口 → 事件循环退出
  ↓
exec() 返回 → main() 返回 → 程序结束
```

---

## 初学者常见问题

**Q: 为什么不用 `return 0;`？**
A: `return app.exec();` 的返回值就是退出码。正常退出时它返回 0，异常退出时返回非零值。比硬编码 `return 0` 更灵活。

**Q: 为什么不 `new QApplication`？**
A: 可以用 `new`，但没必要。栈上创建的对象在 `main()` 结束时自动销毁，不需要手动 `delete`，更安全。

**Q: 如果我想要命令行程序（没界面）呢？**
A: 用 `QCoreApplication` 代替 `QApplication`。`QApplication` 继承自 `QCoreApplication`，多加了 GUI 支持。
