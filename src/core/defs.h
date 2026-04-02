#ifndef DEFS_H
#define DEFS_H

#include <QtGlobal>

// 寄存器数量: RDD + R20~R7F = 71
constexpr int REG_COUNT = 71;
// VM参数数量: 4x4 = 16个/芯片
constexpr int VM_COUNT  = 16;

// 帧格式
constexpr int FRAME_HEADER_SIZE = 24;
constexpr int FRAME_DATA_SIZE   = 328;
constexpr int FRAME_TAIL_SIZE   = 4;
constexpr int FRAME_TOTAL_SIZE  = 352;

// OC操作码
constexpr quint8 OC_WRITE_REGS    = 0x02;  // 写所有寄存器
constexpr quint8 OC_READ_REGS     = 0x09;  // 读寄存器
constexpr quint8 OC_WRITE_VM_ALL  = 0x03;  // 写所有VM
constexpr quint8 OC_WRITE_VM_CHIP = 0x08;  // 写指定芯片VM
constexpr quint8 OC_READ_VM       = 0x07;  // 读VM
constexpr quint8 OC_READ_OC12     = 0x0C;  // 读OC12测试

// 时序模式
constexpr quint8 E62_MODE1 = 0x00;
constexpr quint8 E62_MODE2 = 0x10;
constexpr quint8 E48_MODE1 = 0x01;
constexpr quint8 E48_MODE2 = 0x11;
constexpr quint8 E48_MODE3 = 0x21;

// VM参数结构
struct VmParams {
    quint8  a0          = 255;
    int     theta_x     = 0;
    int     theta_y     = 0;
    int     delta_theta = 0;
    quint8  ampa        = 255;
    quint16 i_val       = 256;
    quint16 q_val       = 256;
};

#endif // DEFS_H
