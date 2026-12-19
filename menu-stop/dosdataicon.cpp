#include "dosdataicon.h"

#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <windows.h>
#include <QString>
#include <QPainter>

#ifdef _MSC_VER
#pragma comment(lib, "iphlpapi.lib")
#endif

namespace {
uint64_t fileTimeToUInt64(const FILETIME& ft) {
    return (static_cast<uint64_t>(ft.dwHighDateTime) << 32) | ft.dwLowDateTime;
}
}

DosDataIcon::DosDataIcon() {
    FILETIME idleTime, kernelTime, userTime;
    if (GetSystemTimes(&idleTime, &kernelTime, &userTime)) {
        m_prevIdle = fileTimeToUInt64(idleTime);
        m_prevKernel = fileTimeToUInt64(kernelTime);
        m_prevUser = fileTimeToUInt64(userTime);
    }

    m_lastNetTick = GetTickCount64();
    readTotalNetworkBytes(m_prevBytes);
}

int DosDataIcon::getCpuUsagePercent() {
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

int DosDataIcon::getNetworkSpeedBytes() {
    uint64_t nowTick = GetTickCount64();
    uint64_t elapsedMs = nowTick - m_lastNetTick;

    if (elapsedMs < 50) {
        return m_lastNetSpeed;
    }

    uint64_t currentBytes = 0;
    if (!readTotalNetworkBytes(currentBytes)) {
        return 0;
    }

    uint64_t deltaBytes = (currentBytes >= m_prevBytes) ? (currentBytes - m_prevBytes) : 0;

    m_prevBytes = currentBytes;
    m_lastNetTick = nowTick;

    m_lastNetSpeed = static_cast<int>((deltaBytes * 8000) / elapsedMs);
    return m_lastNetSpeed;
}

bool DosDataIcon::readTotalNetworkBytes(uint64_t& totalBytes) {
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

static QString formatSpeedShort(int speedBits) {
    if (speedBits < 0) {
        speedBits = 0;
    }
    if (speedBits < 100) {
        return QString::number(speedBits) + "b"; // 0b..99b
    }
    if (speedBits < 1000) {
        return "." + QString::number(speedBits / 100) + "k"; // .1k.. .9k
    }

    int speedKb = speedBits / 1000;
    if (speedKb < 100) {
        return QString::number(speedKb) + "k"; // 1k..99k
    }
    if (speedKb < 1000) {
        return "." + QString::number(speedKb / 100) + "M"; // .1M.. .9M
    }

    int speedMb = speedKb / 1000;
    if (speedMb < 100) {
        return QString::number(speedMb) + "M"; // 1M..99M
    }
    if (speedMb < 1000) {
        return "." + QString::number(speedMb / 100) + "G"; // .1G.. .9G
    }

    int speedGb = speedMb / 1000;
    return QString::number(speedGb) + "G"; // 1G+
}

static int getRamUsagePercent() {
    MEMORYSTATUSEX memStatus;
    memStatus.dwLength = sizeof(memStatus);
    if (!GlobalMemoryStatusEx(&memStatus)) {
        return 0;
    }

    return static_cast<int>(memStatus.dwMemoryLoad);
}

static QIcon createStatsIcon(int cpuPercent, int netKb, int ramPercent) {
    int size = 24;
    QPixmap pixmap(size, size);

    // Kolor tła zależny od obciążenia CPU
    QColor bgColor;
    if (cpuPercent >= 85) {
        bgColor = QColor(128, 0, 32);   // Czerwony (przeciążenie)
    } else if (cpuPercent >= 60) {
        bgColor = QColor(77, 77, 77);   // Pomarańczowy/żółty
    } else {
        bgColor = QColor(0, 0, 110);   // Ciemny zielony (dobry kontrast dla białego tekstu)
    }
    pixmap.fill(bgColor);

    QPainter painter(&pixmap);
    // Wyłączamy wygładzanie tekstu, żeby litery 8-9px na 24x24 były ostre jak brzytwa
    painter.setRenderHint(QPainter::TextAntialiasing, false);
    painter.setPen(Qt::white);

    // Wąska czcionka systemowa Windows (Tahoma / Arial Narrow / Segoe UI)
    QFont font("Small Fonts");
    font.setPixelSize(9);
    font.setBold(true);
    font.setStyleStrategy(QFont::NoAntialias);
    painter.setFont(font);

    // 1. linia: CPU (górna połowa 0..12 px)
    QString line1 = QString::number(cpuPercent) + "%";
    painter.drawText(QRect(0, 2, size, 12), Qt::AlignCenter, line1);

    // 2. linia: Sieć (dolna połowa 12..24 px)
    QString line2 = formatSpeedShort(netKb);
    if (line2.startsWith('.')) {
        QString textWithoutDot = line2.mid(1); // e.g., "5M"
        QFontMetrics fm(font);
        int textWidth = fm.horizontalAdvance(textWithoutDot);
        int dotSize = 2; // 2x2 pixel heavy dot
        int gap = 1;     // 1px space between dot and digit

        int totalWidth = dotSize + gap + textWidth;
        int startX = (size - totalWidth) / 2;

        // Draw 2x2 heavy dot aligned near the baseline (y = 20..21)
        painter.fillRect(startX, 20, dotSize, dotSize, Qt::white);

        // Draw remaining text ("5M") right next to the dot
        painter.drawText(QRect(startX + dotSize + gap, 12, textWidth + 2, 12),
                         Qt::AlignLeft | Qt::AlignVCenter, textWithoutDot);
    } else {
        painter.drawText(QRect(-1, 12, size + 2, 12), Qt::AlignCenter, line2);
    }

    size=size-2;//border around bar
    int clampedRam = (ramPercent < 0) ? 0 : ((ramPercent > 100) ? 100 : ramPercent);
    int ramWidth = (clampedRam * (size)) / 100;
    painter.fillRect(1, 1, size, 2, QColor(100, 100, 100));
    painter.fillRect(1, 1, ramWidth, 2, Qt::white);

    return QIcon(pixmap);
}

QIcon DosDataIcon::createStatsIcon()
{
    int cpu = getCpuUsagePercent();
    int net = getNetworkSpeedBytes();
    int ram = getRamUsagePercent();

    return ::createStatsIcon(cpu, net, ram);
}
