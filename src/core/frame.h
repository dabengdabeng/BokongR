#ifndef FRAME_H
#define FRAME_H

#include "defs.h"
#include <QByteArray>

// 前向声明
struct RegReadResult;
struct VmReadResult;

namespace Frame {

QByteArray buildFrame(quint8 ocCode, quint8 timingMode,
                      int numLine, int numCol,
                      int chipX, int chipY,
                      int packetIdx, int totalPackets,
                      const quint32 regs[REG_COUNT]);

QByteArray buildVmFrame(quint8 ocCode, quint8 timingMode,
                        int numLine, int numCol,
                        int chipX, int chipY,
                        int packetIdx, int totalPackets,
                        const VmParams vms[VM_COUNT]);

bool checkHeader(const QByteArray& data);

struct RegReadResult {
    bool valid = false;
    int chipX = 0, chipY = 0;
    quint32 regs[REG_COUNT] = {};
};
RegReadResult parseRegRead(const QByteArray& data);

struct VmReadResult {
    bool valid = false;
    int chipX = 0, chipY = 0;
    VmParams vms[VM_COUNT] = {};
};
VmReadResult parseVmRead(const QByteArray& data);

int getChipX(const QByteArray& data);
int getChipY(const QByteArray& data);
quint8 getOcCode(const QByteArray& data);

} // namespace Frame

#endif // FRAME_H
