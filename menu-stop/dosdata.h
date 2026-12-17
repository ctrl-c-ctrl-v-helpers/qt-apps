#ifndef DOSDATA_H
#define DOSDATA_H

#include <cstdint>

class DosData {
public:
    DosData();

    int getCpuUsagePercent();
    int getNetworkSpeedKb();

private:
    uint64_t m_prevIdle = 0;
    uint64_t m_prevKernel = 0;
    uint64_t m_prevUser = 0;
    int m_lastCpuPercent = 0;

    uint64_t m_lastNetTick = 0;
    uint64_t m_prevBytes = 0;
    int m_lastNetSpeedKb = 0;

    static bool readTotalNetworkBytes(uint64_t& totalBytes);
};

#endif // DOSDATA_H
