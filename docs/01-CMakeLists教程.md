# 01 — CMakeLists.txt 教程

## CMake 是什么？

CMake 是一个**构建配置工具**。你不需要直接写 Makefile（那太痛苦了），而是写一个 `CMakeLists.txt`，CMake 会自动帮你生成编译用的 Makefile 或 Ninja 文件。

简单说：**CMakeLists.txt 告诉编译器"要编译哪些文件、依赖哪些库、怎么链接"。**

---

## 逐行解读

### 1. 最低版本和项目名

```cmake
cmake_minimum_required(VERSION 3.16)
project(BokongR LANGUAGES CXX)
```

- `cmake_minimum_required` — 要求用户的 CMake 版本 ≥ 3.16（Qt6 需要较新的 CMake）
- `project(BokongR ...)` — 项目名叫 BokongR，使用 C++ 语言（CXX = C++）

### 2. C++ 标准设置

```cmake
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
```

- `CMAKE_CXX_STANDARD 17` — 使用 C++17 标准。为什么用 17？
  - `constexpr` 更强大（defs.h 中大量使用）
  - 结构化绑定、`if constexpr` 等现代特性
  - Qt6 本身就要求 C++17
- `CMAKE_CXX_STANDARD_REQUIRED ON` — 如果编译器不支持 C++17，直接报错而不是降级

### 3. Qt 自动化工具

```cmake
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)
```

这是 Qt 特有的三个自动化开关：

| 开关 | 全称 | 作用 |
|------|------|------|
| **AUTOMOC** | Automatic Meta-Object Compiler | 自动处理 `Q_OBJECT` 宏，生成元对象代码 |
| **AUTORCC** | Automatic Resource Compiler | 自动编译 `.qrc` 资源文件（图片、图标等） |
| **AUTOUIC** | Automatic UI Compiler | 自动编译 `.ui` 界面文件（本项目中没用） |

**初学者重点理解 AUTOMOC**：Qt 的信号槽机制依赖于"元对象系统"。任何包含 `Q_OBJECT` 宏的类，都需要用 `moc`（Meta-Object Compiler）工具额外生成一段 C++ 代码。开了 `AUTOMOC` 后，CMake 自动帮你做这件事，你完全不用管。

### 4. 查找 Qt 库

```cmake
find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Network Sql)
```

这行告诉 CMake："去系统里找 Qt6，我需要以下模块"：

| 模块 | 用途 | 项目中用到的地方 |
|------|------|-----------------|
| **Core** | 核心功能：QString、QByteArray、信号槽等 | 所有文件 |
| **Gui** | 图形相关：字体、颜色、图片 | 界面显示 |
| **Widgets** | UI 控件：按钮、输入框、窗口 | mainwindow |
| **Network** | 网络通信：QTcpSocket | netclient |
| **Sql** | 数据库操作：QSqlDatabase、QSqlQuery | databasemanager |

`REQUIRED` 表示如果找不到 Qt6 就直接报错停止。

### 5. 定义可执行文件

```cmake
add_executable(BokongR
    src/main.cpp
    src/core/defs.h
    src/core/frame.h
    src/core/frame.cpp
    src/network/netclient.h
    src/network/netclient.cpp
    src/database/databasemanager.h
    src/database/databasemanager.cpp
    src/ui/mainwindow.h
    src/ui/mainwindow.cpp
)
```

`add_executable` 定义要生成的 exe 文件。列出所有源文件（.cpp 和 .h）。

**为什么 .h 文件也要列出来？** 虽然 .h 不直接编译，但列出后 CMake 知道这些文件属于这个项目，在 IDE（如 Qt Creator）中会显示在项目树里。

### 6. 头文件搜索路径

```cmake
target_include_directories(BokongR PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
```

这行让 `#include` 能找到头文件。比如在 main.cpp 中写：
```cpp
#include "ui/mainwindow.h"   // 会在 src/ 目录下查找
```

- `PRIVATE` — 只对本目标可见（其他项目不会继承这个路径）
- `CMAKE_CURRENT_SOURCE_DIR` — CMakeLists.txt 所在的目录

### 7. 链接库

```cmake
target_link_libraries(BokongR PRIVATE
    Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Network Qt6::Sql
)
```

告诉链接器："把 Qt 的这5个模块链接进来"。`Qt6::Core` 这种写法是 CMake 的"目标"语法，比直接写库文件路径更跨平台。

---

## 编译流程总结

```
CMakeLists.txt
     ↓  cmake --build .
   [Ninja/Make]
     ↓  调用编译器
  .cpp → .obj (编译)
     ↓  调用链接器
  .obj → BokongR.exe (链接)
```

## 初学者常见问题

**Q: 为什么不用 qmake (.pro)？**
A: Qt6 官方推荐 CMake。qmake 是 Qt 专有的，CMake 更通用，大型项目都用 CMake。

**Q: 为什么要手动列出所有源文件？**
A: CMake 不会自动扫描目录（不像某些构建工具）。你告诉它哪些文件要编译，它就编译哪些。好处是明确，不会意外编译不需要的文件。

**Q: 修改了 CMakeLists.txt 后怎么办？**
A: 重新运行一次 `cmake --build .`，CMake 会自动检测到配置变更并重新生成构建文件。
