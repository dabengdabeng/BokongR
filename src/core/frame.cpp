#include "defs.h"
#include "frame.h"
#include <cstring>

namespace Frame {

static void writeU32(quint8* p, quint32 v)
{
    p[0] = (v >> 24) & 0xFF;
    p[1] = (v >> 16) & 0xFF;
    p[2] = (v >>  8) & 0xFF;
    p[3] =  v        & 0xFF;
}

static quint32 readU32(const quint8* p)
{
    return (quint32(p[0]) << 24) | (quint32(p[1]) << 16)
         | (quint32(p[2]) <<  8) |  quint32(p[3]);
}

// 寄存器索引 -> 地址映射
// index 0 = RDD(0xDD)
// index 1~16 = R20~R2F (0x20~0x2F)
// index 17~32 = R30~R3F (0x30~0x3F)
// index 33~48 = R50~R5F (0x50~0x5F)
// index 49~54 = R60~R65 (0x60~0x65)
// index 55~70 = R70~R7F (0x70~0x7F)
static int regAddr(int index)
{
    if (index == 0)           return 0xDD;
    if (index >= 1  && index <= 16) return 0x20 + (index - 1);
    if (index >= 17 && index <= 32) return 0x30 + (index - 17);
    if (index >= 33 && index <= 48) return 0x50 + (index - 33);
    if (index >= 49 && index <= 54) return 0x60 + (index - 49);
    if (index >= 55 && index <= 70) return 0x70 + (index - 55);
    return 0;
}

QByteArray buildFrame(quint8 ocCode, quint8 timingMode,
                      int numLine, int numCol,
                      int chipX, int chipY,
                      int packetIdx, int totalPackets,
                      const quint32 regs[REG_COUNT])
{
    QByteArray frame(FRAME_TOTAL_SIZE, 0);
    auto* p = reinterpret_cast<quint8*>(frame.data());

    // 帧头 (24字节)
    p[0] = 0x55; p[1] = 0xAA; p[2] = 0xAA; p[3] = 0x55;  // 同步头
    writeU32(p + 4,  quint32(totalPackets));  // 总包数
    writeU32(p + 8,  quint32(packetIdx));     // 当前包序号
    writeU32(p + 12, quint32(chipX));         // 芯片X坐标
    writeU32(p + 16, quint32(chipY));         // 芯片Y坐标
    p[18] = timingMode;
    p[19] = ocCode;
    // p[20~23] 保留填0

    // 数据区 (328字节): 71个寄存器 x 4字节 = 284字节 + 剩余填0
    for (int i = 0; i < REG_COUNT && i * 4 + 4 <= FRAME_DATA_SIZE; ++i) {
        writeU32(p + FRAME_HEADER_SIZE + i * 4, regs[i]);
    }

    // 帧尾 (4字节)
    int tailOff = FRAME_HEADER_SIZE + FRAME_DATA_SIZE;
    p[tailOff]     = 0x7E;
    p[tailOff + 1] = 0x7E;
    p[tailOff + 2] = 0x7E;
    p[tailOff + 3] = 0x7E;

    return frame;
}

// 构建VM帧 (用VmParams数组)
QByteArray buildVmFrame(quint8 ocCode, quint8 timingMode,
                        int numLine, int numCol,
                        int chipX, int chipY,
                        int packetIdx, int totalPackets,
                        const VmParams vms[VM_COUNT])
{
    // 把VmParams打包到寄存器数组中
    quint32 regs[REG_COUNT] = {};
    for (int i = 0; i < VM_COUNT; ++i) {
        // 每个VM占2个寄存器: I和Q
        regs[i * 2]     = quint32(vms[i].i_val);
        regs[i * 2 + 1] = quint32(vms[i].q_val);
    }
    return buildFrame(ocCode, timingMode, numLine, numCol,
                      chipX, chipY, packetIdx, totalPackets, regs);
}

// 校验帧头
bool checkHeader(const QByteArray& data)
{
    if (data.size() < FRAME_HEADER_SIZE) return false;
    auto* p = reinterpret_cast<const quint8*>(data.constData());
    return p[0] == 0x55 && p[1] == 0xAA && p[2] == 0xAA && p[3] == 0x55;
}

RegReadResult parseRegRead(const QByteArray& data)
{
    RegReadResult r;
    if (data.size() < FRAME_HEADER_SIZE + REG_COUNT * 4) return r;
    auto* p = reinterpret_cast<const quint8*>(data.constData());
    r.chipX = int(readU32(p + 12));
    r.chipY = int(readU32(p + 16));
    for (int i = 0; i < REG_COUNT; ++i)
        r.regs[i] = readU32(p + FRAME_HEADER_SIZE + i * 4);
    r.valid = true;
    return r;
}

VmReadResult parseVmRead(const QByteArray& data)
{
    VmReadResult r;
    if (data.size() < FRAME_HEADER_SIZE + VM_COUNT * 8) return r;
    auto* p = reinterpret_cast<const quint8*>(data.constData());
    r.chipX = int(readU32(p + 12));
    r.chipY = int(readU32(p + 16));
    for (int i = 0; i < VM_COUNT; ++i) {
        r.vms[i].i_val = quint16(readU32(p + FRAME_HEADER_SIZE + i * 8));
        r.vms[i].q_val = quint16(readU32(p + FRAME_HEADER_SIZE + i * 8 + 4));
    }
    r.valid = true;
    return r;
}

int getChipX(const QByteArray& data)
{
    if (data.size() < 20) return -1;
    auto* p = reinterpret_cast<const quint8*>(data.constData());
    return int(readU32(p + 12));
}

int getChipY(const QByteArray& data)
{
    if (data.size() < 20) return -1;
    auto* p = reinterpret_cast<const quint8*>(data.constData());
    return int(readU32(p + 16));
}

quint8 getOcCode(const QByteArray& data)
{
    if (data.size() < 20) return 0;
    auto* p = reinterpret_cast<const quint8*>(data.constData());
    return p[19];
}

} // namespace Frame
