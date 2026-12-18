/* This file was created with AI assistance */

#include "menustop.h"
#include "./ui_menustop.h"

#include <QString>
#include <QStringList>
#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QDirIterator>
#include <QGridLayout>
#include <QPushButton>
#include <QProcess>
#include <QUrl>
#include <algorithm>
#include <QKeyEvent>
#include <QLabel>
#include "verticallabel.h"
#include <QCursor>
#include <QScreen>
#include "hoverbutton.h"
#include "subdirwindow.h"
#include <QTimer>
#include "versiondialog.h"
#include <QStyle>
#include <QFileIconProvider>
#include <QFuture>
#include <QMessageBox>
#include "commonwindowlogic.h"
#include <QPainter>

MenuStop::MenuStop(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MenuStop)
    , subDirWindow( nullptr )
    , subDirId(-1)
    , iconThreadsNum(0)
    , ctrlSpaceRegistered(false)
    , hoveredButtonId(-1)
    , buttonsColumnId( 1 )
    , reversedExpansion( false )
    , activatedByHotkey( false )
{
    QString configPath;
    QStringList args = QCoreApplication::arguments();
    if( args.size() == 2 )
    {
        configPath = args[1];
    }
    else
    {
        configPath="menu-stop.ini";
    }

    config = new Config(configPath);

    if( config->dirPath.isEmpty() )
    {
        QMessageBox::critical(this, "menu-stop.exe", "Error:\nShortcuts dir path is empty / menu-stop.ini file is missing." );
        throw std::invalid_argument("Shortcuts dir path is empty");
    }

    checkFilesForShortcuts( config->dirPath, shortcuts );
    ui->setupUi(this);

    HWND hwnd = (HWND)this->winId();

    BOOL regLeft = RegisterHotKey(hwnd, ID_CTRL_SPACE, MOD_CONTROL, VK_SPACE);

    if (regLeft) {
        ctrlSpaceRegistered = true;
    }

    populateGrid();

    this->setWindowFlags(Qt::Window | Qt::FramelessWindowHint | Qt::WindowMinimizeButtonHint | Qt::WindowCloseButtonHint);
    this->setStyleSheet(QString("QMainWindow { border: 1px solid %1; background-color: %2}").arg(config->menuColorBorder, config->menuColorBackground));

    ui->centralwidget->layout()->setSizeConstraint(QLayout::SetFixedSize);
    this->adjustSize();


    QTimer::singleShot(3000, this, [this]() {
        if( config->dosDataTimer == 0) {
            icon = QIcon( config->iconPath );
            iconClicked = QIcon( config->iconClickedPath );
            setWindowIcon(icon);
        }
        else
        {
            dosDataUpdate();
        }

        setWindowTitle(QString("\u200B"));


        this->minimizeApp();
    });

    connect(qApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
        // Qt::ApplicationInactive user clicked outside app
        if (state == Qt::ApplicationInactive) {
            QTimer::singleShot(1000, this, [this]() {
                if (QApplication::activeWindow() == nullptr) {
                    this->minimizeApp();
                }
            });
        }
    });

    if( config->dosDataTimer > 0)
    {
        connect(&dosDataTimer, &QTimer::timeout, this, &MenuStop::dosDataUpdate);

        dosDataTimer.start(config->dosDataTimer * 1000);
    }
}



void MenuStop::dosDataUpdate()
{

    this->setWindowIcon(dosData.createStatsIcon());
}

bool MenuStop::nativeEvent(const QByteArray &eventType, void *message, qintptr *result)
{
    Q_UNUSED(result);

    if (eventType == "windows_generic_MSG" || eventType == "windows_dispatcher_MSG") {
        MSG *msg = static_cast<MSG*>(message);

        if (msg->message == WM_HOTKEY) {
            int hotkeyId = static_cast<int>(msg->wParam);

            if (hotkeyId == ID_CTRL_SPACE ) {

                if( this->isMinimized() || this->isHidden() )
                {
                    this->config->keyboardControl = true;
                    activatedByHotkey = true;

                    HWND hwnd = (HWND)this->winId();

                    if (this->isMinimized()) {
                        ShowWindow(hwnd, SW_RESTORE);
                    } else {
                        ShowWindow(hwnd, SW_SHOW);
                    }

                    SetForegroundWindow(hwnd);
                    this->raise();

                    hoveredButtonId = gridLayout->rowCount()-1;
                    HoverButton *btn = buttonAtPosition();
                    btn->setStyleSheet( config->buttonStyleKbdHover );
                    if( config->dosDataTimer == 0) {
                        setWindowIcon(iconClicked);
                    }
                }
                else
                {
                    this->minimizeApp();
                    this->requestCloseChild();
                }
                return true;
            }
        }
    }

    return QMainWindow::nativeEvent(eventType, message, result);
}


void MenuStop::minimizeApp()
{
    unHoverKbd( this );
    this->config->keyboardControl = false;
    activatedByHotkey = false;
    this->config->xPosInvalid = true;
    this->requestCloseChild();
    this->showMinimized();
    if( config->dosDataTimer == 0) {
        setWindowIcon(icon);
    }
}

MenuStop::~MenuStop()
{
    HWND hwnd = (HWND)this->winId();
    UnregisterHotKey(hwnd, ID_CTRL_SPACE);

    delete config;
    delete ui;
}

void MenuStop::populateGrid() {

    QHBoxLayout *mainLayout = new QHBoxLayout(ui->centralwidget);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);

    VerticalLabel *banner = new VerticalLabel();
    banner->setFixedWidth(30); // Szerokość paska
    banner->setStyleSheet(
        QString(
        "background: qlineargradient(x1:0, y1:1, x2:0, y2:0, stop:0 %1, stop:1 %2);"
        "border-right: 1px solid #ffffff;"
            ).arg(config->menuColorStart, config->menuColorStop)
        );

    QString menuName;
    if( ! ctrlSpaceRegistered ) {
        menuName = "NO CTRL+SPACE! ";
    }
    menuName += config->menuName;
    banner->setText(menuName);
    banner->setFont(QFont("Consolas"));
    banner->setStyleSheet(banner->styleSheet() + "color: white");

    connect(banner, &VerticalLabel::versionClicked, this, &MenuStop::showVersionDialog);

    gridLayout = new QGridLayout();
    gridLayout->setSpacing(0);
    gridLayout->setContentsMargins(5, 5, 5, 5);

    for( int i=0; i<shortcuts.size(); ++i )
    {
        HoverButton *btn = createHoverButton( this, i );

        gridLayout->addWidget(btn, i, buttonsColumnId);
    }

    mainLayout->addWidget(banner);
    mainLayout->addLayout(gridLayout);
}

void MenuStop::showVersionDialog() {
    VersionDialog *dialog = new VersionDialog(this);
    dialog->exec();
    delete dialog; // Safe layout cleanup immediately after closure

    this->minimizeApp();
}

HoverButton *MenuStop::buttonAtPosition()
{
    return getButtonAtHoveredPosition( this );
}

void MenuStop::checkFilesForShortcuts(const QString &path, QVector<Lnk> &shortcuts) {
    QDir directory(path);

    QDirIterator it(path,QDir::AllEntries | QDir::System | QDir::Hidden | QDir::NoDotAndDotDot );
    while( it.hasNext() ) {
        it.next();
        QFileInfo fileInfo = it.fileInfo();
        if (
            ( fileInfo.isShortcut() || fileInfo.isDir() || fileInfo.absoluteFilePath().endsWith(".txtlnk", Qt::CaseInsensitive)) //check if that file should be processed
            and
            ( (not fileInfo.absoluteFilePath().endsWith("SELF-LINK.lnk", Qt::CaseInsensitive)) and (not fileInfo.absoluteFilePath().endsWith("SELF-LINK.txtlnk", Qt::CaseInsensitive)) )
                //self link is not processed directly
            )
        {
            Lnk s( fileInfo.absoluteFilePath(), config->iconSize );

            if( fileInfo.isDir() && ( not fileInfo.absoluteFilePath().endsWith(".lnk", Qt::CaseInsensitive)) )
            {
                s.subDir = new QVector<Lnk>;
                checkFilesForShortcuts( s.path, *s.subDir );
                if( s.subDir->size() == 0 )
                {
                    delete s.subDir;
                    s.subDir=nullptr;
                }
                else
                {
                    s.name += "     🞂";
                }

                QFileInfo selfTxtLink( fileInfo.absoluteFilePath() + "/SELF-LINK.txtlnk" );
                if( selfTxtLink.isFile() )
                {
                    s.reLink( "/SELF-LINK.txtlnk" );
                }
                QFileInfo selfLink( fileInfo.absoluteFilePath() + "/SELF-LINK.lnk" );
                if( selfLink.isShortcut() )
                {
                    s.reLink( "/SELF-LINK.lnk" );
                }
            }
            shortcuts.push_back(s);
        }
    }

    std::sort(shortcuts.begin(), shortcuts.end(), [](const Lnk &a, const Lnk &b) {
        return QString::localeAwareCompare(a.name, b.name) < 0;
    });

    for( int i=0; i<shortcuts.size(); ++i )
    {
        shortcuts[i].removeThreeDashesFromName();
        shortcuts[i].name += "     ";
    }
}

void MenuStop::requestCloseChild()
{ 
    doRequestCloseChild(this);
}


void MenuStop::changeEvent(QEvent *event)
{
    if (event->type() == QEvent::ActivationChange) {
        if (!this->isActiveWindow()) {

            QWidget *activeWin = QApplication::activeWindow();

            bool isOurPopup = (activeWin && activeWin->parent() == this && activeWin->inherits("QDialog"));

            if (!subDirWindow && !isOurPopup) { //focus lost, hide app
                this->minimizeApp();
            }
        }
        else //app window is active
        {
            if( config->xPosInvalid )
            {
                if( activatedByHotkey )
                {
                    QRect screen;

                    if( config->preferMainScreen )
                    {
                        screen = QGuiApplication::primaryScreen()->availableGeometry();
                    }
                    else
                    { //find screen without cursor if possible
                        QPoint cursorGlobalPos = QCursor::pos();
                        QList<QScreen*> screens = QGuiApplication::screens();
                        if( screens.size() == 1 )
                        {
                            screen = screens.at(0)->availableGeometry();
                        }
                        else
                        {
                            for (int i = 0; i < screens.size(); ++i) {
                                QRect availableGeometry = screens.at(i)->availableGeometry();
                                if( ! ( availableGeometry.contains(cursorGlobalPos) ) )
                                {
                                    screen = availableGeometry;
                                }
                            }
                        }
                    }

                    int screenHeight = screen.height();
                    int screenTop = screen.top();

                    int topLeftX = getXPos( screen.left() + config->windowOffsetX );
                    int topLeftY = screenTop + screenHeight - this->height() - config->windowOffsetY;
                    this->move(topLeftX, topLeftY);
                    config->xPosInvalid = false;
                }
                else //activated by mouse click
                {
                    if( ! underMouse() ) {
                        QPoint cursorGlobalPos = QCursor::pos();
                        QScreen *screenAtCursor = QGuiApplication::screenAt(cursorGlobalPos);
                        if (screenAtCursor) {
                            int screenHeight = screenAtCursor->availableGeometry().height();
                            int screenTop = screenAtCursor->availableGeometry().top();

                            int topLeftX = getXPos( cursorGlobalPos.x() );
                            int topLeftY = screenTop + screenHeight - this->height() - config->windowOffsetY;
                            this->move(topLeftX, topLeftY);
                            config->xPosInvalid = false;
                        }
                        if( config->dosDataTimer == 0) {
                            setWindowIcon(iconClicked);
                        }
                    }
                }
            }
        }
    }
    QMainWindow::changeEvent(event);
}

int MenuStop::getXPos( int x ) {
    const int QuantOfX=32;
    x-=QuantOfX;

    for( int i=0; i<xPositions.size(); ++i )
    {
        if( qAbs(xPositions[i] - x) < QuantOfX )
        {
            return xPositions[i];
        }
    }

    xPositions.push_back(x);
    return x;
}

void MenuStop::keyPressEvent(QKeyEvent *event) {
    if( ! processKeyPressEvent( event, this ))
    {
        if (event->key() == Qt::Key_Escape)
        {
            this->minimizeApp();
            this->config->xPosInvalid = true;
            this->config->keyboardControl = false;
        }
        else if( event->key() == Qt::Key_F5)
        {
            HWND hwnd = (HWND)this->winId();
            UnregisterHotKey(hwnd, ID_CTRL_SPACE);

            QString shortcutPwd = QDir::currentPath();
            QString appPath = QCoreApplication::applicationFilePath();
            QStringList args = QCoreApplication::arguments();
            args.removeFirst();
            QProcess::startDetached(appPath, args, shortcutPwd);
            QCoreApplication::quit();
        }
        else
        {
            QMainWindow::keyPressEvent(event);
        }
    }
}

