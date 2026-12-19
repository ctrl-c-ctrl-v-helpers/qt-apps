#ifndef DOSDATAICON_H
#define DOSDATAICON_H

#include <cstdint>
#include <QIcon>

class DosDataIcon {
public:
    DosDataIcon();

    QIcon createStatsIcon();

private:
        int getCpuUsagePercent();
        int getNetworkSpeedBytes();


    uint64_t m_prevIdle = 0;
    uint64_t m_prevKernel = 0;
    uint64_t m_prevUser = 0;
    int m_lastCpuPercent = 0;

    uint64_t m_lastNetTick = 0;
    uint64_t m_prevBytes = 0;
    int m_lastNetSpeed = 0;

    static bool readTotalNetworkBytes(uint64_t& totalBytes);
};

#endif // DOSDATAICON_H
