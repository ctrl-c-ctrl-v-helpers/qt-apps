#include "dosdata.h"

#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <windows.h>

#ifdef _MSC_VER
#pragma comment(lib, "iphlpapi.lib")
#endif

namespace {
uint64_t fileTimeToUInt64(const FILETIME& ft) {
    return (static_cast<uint64_t>(ft.dwHighDateTime) << 32) | ft.dwLowDateTime;
}
}

DosData::DosData() {
    FILETIME idleTime, kernelTime, userTime;
    if (GetSystemTimes(&idleTime, &kernelTime, &userTime)) {
        m_prevIdle = fileTimeToUInt64(idleTime);
        m_prevKernel = fileTimeToUInt64(kernelTime);
        m_prevUser = fileTimeToUInt64(userTime);
    }

    m_lastNetTick = GetTickCount64();
    readTotalNetworkBytes(m_prevBytes);
}

int DosData::getCpuUsagePercent() {
    FILETIME idleTime, kernelTime, userTime;
    if (!GetSystemTimes(&idleTime, &kernelTime, &userTime)) {
        return 0;
    }

    uint64_t idle = fileTimeToUInt64(idleTime);
    uint64_t kernel = fileTimeToUInt64(kernelTime);
    uint64_t user = fileTimeToUInt64(userTime);

    uint64_t idleDiff = idle - m_prevIdle;
    uint64_t kernelDiff = kernel - m_prevKernel;
    uint64_t userDiff = user - m_prevUser;

    m_prevIdle = idle;
    m_prevKernel = kernel;
    m_prevUser = user;

    uint64_t totalSystem = kernelDiff + userDiff;
    if (totalSystem == 0 || idleDiff > totalSystem) {
        return m_lastCpuPercent;
    }

    m_lastCpuPercent = static_cast<int>(((totalSystem - idleDiff) * 100) / totalSystem);
    return m_lastCpuPercent;
}

int DosData::getNetworkSpeedKb() {
    uint64_t nowTick = GetTickCount64();
    uint64_t elapsedMs = nowTick - m_lastNetTick;

    if (elapsedMs < 50) {
        return m_lastNetSpeedKb;
    }

    uint64_t currentBytes = 0;
    if (!readTotalNetworkBytes(currentBytes)) {
        return 0;
    }

    uint64_t deltaBytes = (currentBytes >= m_prevBytes) ? (currentBytes - m_prevBytes) : 0;

    m_prevBytes = currentBytes;
    m_lastNetTick = nowTick;

    m_lastNetSpeedKb = static_cast<int>((deltaBytes * 1000) / (elapsedMs * 1024));
    return m_lastNetSpeedKb;
}

bool DosData::readTotalNetworkBytes(uint64_t& totalBytes) {
    PMIB_IF_TABLE2 ifTable = nullptr;
    if (GetIfTable2(&ifTable) != NO_ERROR || !ifTable) {
        return false;
    }

    totalBytes = 0;

    for (ULONG i = 0; i < ifTable->NumEntries; ++i) {
        const MIB_IF_ROW2& row = ifTable->Table[i];

        if (row.OperStatus != IfOperStatusUp ||
            row.Type == IF_TYPE_SOFTWARE_LOOPBACK ||
            row.Type == IF_TYPE_TUNNEL ||
            !row.InterfaceAndOperStatusFlags.HardwareInterface) {
            continue;
        }

        totalBytes += row.InOctets + row.OutOctets;
    }

    FreeMibTable(ifTable);
    return true;
}
