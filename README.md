# BokongR v1.0

有源相控阵雷达波控上位机 — Qt/C++ 实现。

## 项目简介

BokongR 是一个用于有源相控阵雷达芯片测试的上位机软件，基于 Qt 6 + CMake 构建。主要功能：

- 🔧 **芯片寄存器配置** — 支持大规模阵列（最大 64×64）的批量寄存器读写
- 🌐 **TCP 网络通信** — 通过 FPGA 转网口协议与硬件交互
- 💾 **SQLite 数据库** — 存储配置数据、测量结果和波束码表
- 📊 **可视化界面** — 寄存器编辑、阵列扫描、状态监控

## 硬件架构

```
上位机 (BokongR) ←→ TCP/以太网 ←→ FPGA ←→ 菊花链级联芯片阵列
```

- 双路串行移位锁存协议（Data0/Data1）
- 每帧 24 时钟周期
- 上升沿触发
- 每个芯片约 80 个寄存器

## 目录结构

```
BokongR/v1.0/
├── CMakeLists.txt          # CMake 构建脚本
├── src/
│   ├── main.cpp            # 程序入口
│   ├── core/
│   │   ├── defs.h          # 全局定义与常量
│   │   └── frame.h/cpp     # 数据帧封装
│   ├── network/
│   │   └── netclient.h/cpp # TCP 网络客户端
│   ├── database/
│   │   └── databasemanager.h/cpp  # SQLite 数据库管理
│   └── ui/
│       └── mainwindow.h/cpp       # 主界面
├── docs/                   # 教程文档
│   ├── 00-项目总览.md
│   ├── 01-CMakeLists教程.md
│   ├── 02-main.cpp教程.md
│   ├── 03-defs.h教程.md
│   ├── 04-frame教程.md
│   ├── 05-netclient教程.md
│   ├── 06-databasemanager教程.md
│   ├── 07a-mainwindow教程-上.md
│   ├── 07b-mainwindow教程-下.md
│   └── 08-Qt基础知识补充.md
└── .gitignore
```

## 编译要求

- Qt 6.x（推荐 6.10.2）
- CMake 3.16+
- MinGW 13.1.0 (64-bit) 或兼容编译器
- Ninja（可选，推荐）

## 编译步骤

```bash
mkdir build && cd build
cmake -G Ninja -DCMAKE_BUILD_TYPE=Release ..
cmake --build .
```

## 教程文档

`docs/` 目录包含从零开始的完整教程，适合 Qt 初学者：

1. **项目总览** — 了解整体架构和设计思路
2. **CMakeLists** — 构建系统详解
3. **main.cpp** — Qt 程序入口和事件循环
4. **defs.h** — 全局定义与协议常量
5. **frame** — 数据帧的封装与解析
6. **netclient** — TCP 网络通信实现
7. **databasemanager** — SQLite 数据库操作
8. **mainwindow** — 主界面设计与实现（上下两篇）
9. **Qt 基础知识补充** — 信号槽、布局、样式表等

## License

MIT
