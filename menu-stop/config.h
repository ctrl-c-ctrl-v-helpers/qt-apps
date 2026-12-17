#ifndef CONFIG_H
#define CONFIG_H

#include <QString>

class Config
{
public:
    Config( QString configPath );

    QString dirPath;
    QString iconPath;
    QString iconClickedPath;
    QString menuName;
    int windowOffsetY;
    int windowOffsetX;
    QString menuColorStart;
    QString menuColorStop;
    int iconSize;
    QString menuColorText;
    QString menuColorTextHover;
    QString menuColorBackgroundHover;
    QString menuColorBackground;
    QString menuColorBorder;

    QString menuColorTextHoverKbd;
    QString menuColorBackgroundHoverKbd;

    int dosDataTimer;

    bool keyboardControl;

    QString buttonStyleNormal;
    QString buttonStyleKbdHover;
    QString buttonStyleMouseHover;

    int xPosInvalid;

    bool preferMainScreen;

};

#endif // CONFIG_H
