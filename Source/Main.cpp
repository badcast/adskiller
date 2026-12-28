#include <QApplication>
#include <QBuffer>
#include <QColor>
#include <QCursor>
#include <QDataStream>
#include <QDir>
#include <QEasingCurve>
#include <QFile>
#include <QFont>
#include <QFontMetrics>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocalServer>
#include <QLocalSocket>
#include <QLockFile>
#include <QMessageBox>
#include <QPainter>
#include <QPalette>
#include <QParallelAnimationGroup>
#include <QPixmap>
#include <QPropertyAnimation>
#include <QScreen>
#include <QSocketNotifier>
#include <QStandardPaths>
#include <QStyleFactory>
#include <QTimer>
#include <QWidget>
#include <cmath>

#ifdef Q_OS_UNIX
#include <csignal>
#include <sys/socket.h>
#include <unistd.h>
#endif

#include "Begin.h"
#include "MainWindow.h"
#include "Network.h"
#include "ThemeManager.h"

constexpr auto ShowCommandPipe = "adskiller_window_show";
constexpr auto HideCommandPipe = "adskiller_window_hide";
constexpr auto InstanceServerName = "imister.kz-app_adskiller_v1_ipc";

#ifdef Q_OS_UNIX
static int g_sigFd[2] = {-1, -1};

static void posixSignalHandler(int)
{
    char byte = 1;
    const auto ignored = ::write(g_sigFd[0], &byte, sizeof(byte));
    (void)ignored;
}

static void installUnixSignalHandlers(QApplication &app)
{
    if (::socketpair(AF_UNIX, SOCK_STREAM, 0, g_sigFd) != 0)
        return;

    auto *notifier = new QSocketNotifier(g_sigFd[1], QSocketNotifier::Read, &app);
    QObject::connect(notifier, &QSocketNotifier::activated, &app, [notifier]() {
        notifier->setEnabled(false);
        char buf[16];
        const auto ignored = ::read(g_sigFd[1], buf, sizeof(buf));
        (void)ignored;
        QCoreApplication::quit();
    });

    struct sigaction sa{};
    sa.sa_handler = posixSignalHandler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART;
    ::sigaction(SIGINT, &sa, nullptr);
    ::sigaction(SIGTERM, &sa, nullptr);
}

static void cleanupUnixSignalHandlers()
{
    if (g_sigFd[0] >= 0)
    {
        ::close(g_sigFd[0]);
        g_sigFd[0] = -1;
    }
    if (g_sigFd[1] >= 0)
    {
        ::close(g_sigFd[1]);
        g_sigFd[1] = -1;
    }
}
#endif

static QString lockFilePath(const QString &name)
{
    QString dir = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    if (dir.isEmpty())
        dir = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
    return QDir(dir).filePath(name);
}

bool checkout();
QWidget *createBanner();
void dismissBanner(QWidget *banner);

class CyberStreamOverlay : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(qreal phase READ phase WRITE setPhase)

public:
    explicit CyberStreamOverlay(QWidget *parent = nullptr)
        : QWidget(parent)
        , m_phase(0.0)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_NoSystemBackground);
        setStyleSheet("background: transparent; border: none;");

        auto *anim = new QPropertyAnimation(this, "phase", this);
        anim->setDuration(2200);
        anim->setStartValue(0.0);
        anim->setEndValue(1.0);
        anim->setLoopCount(-1);
        anim->start();
    }

    qreal phase() const
    {
        return m_phase;
    }
    void setPhase(qreal p)
    {
        m_phase = p;
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);
        painter.setRenderHint(QPainter::TextAntialiasing, true);

        const qreal boundW = qMin<qreal>(300.0, width());
        const qreal totalH = height();

        QFont font("Consolas", 8, QFont::Bold);
        font.setStyleHint(QFont::Monospace);
        painter.setFont(font);
        QFontMetrics fm(font);

        const qreal charH = fm.height() * 0.95;
        const qreal charW = fm.horizontalAdvance(QLatin1Char('0'));
        const QString streamData = QStringLiteral("1010110010110100101001101010100101101010110100101010");

        const qreal colX[] = {18.0, 58.0, 110.0, 175.0, 235.0, 285.0};
        const qreal colSpeeds[] = {1.35, 0.95, 1.60, 1.15, 1.45, 0.85};
        const int colsCount = sizeof(colX) / sizeof(colX[0]);

        for (int c = 0; c < colsCount; ++c)
        {
            if (colX[c] > boundW)
                continue;

            qreal shift = std::fmod(m_phase * colSpeeds[c] * totalH, totalH);

            QLinearGradient lineGrad(colX[c], totalH, colX[c], 0);
            lineGrad.setColorAt(0.0, QColor(0, 245, 255, 0));
            lineGrad.setColorAt(0.5, QColor(0, 245, 255, 45));
            lineGrad.setColorAt(1.0, QColor(0, 245, 255, 10));

            painter.setPen(QPen(QBrush(lineGrad), 1.0, Qt::DashLine));
            painter.drawLine(QPointF(colX[c], totalH), QPointF(colX[c], 0));

            qreal pulseY = totalH - shift;
            QLinearGradient beamGrad(colX[c], pulseY + 45.0, colX[c], pulseY - 45.0);
            beamGrad.setColorAt(0.0, QColor(0, 245, 255, 0));
            beamGrad.setColorAt(0.5, QColor(255, 255, 255, 180));
            beamGrad.setColorAt(1.0, QColor(0, 245, 255, 0));

            painter.setPen(QPen(QBrush(beamGrad), 1.6));
            painter.drawLine(QPointF(colX[c], pulseY + 45.0), QPointF(colX[c], pulseY - 45.0));

            for (qreal y = totalH + charH; y >= -charH; y -= charH)
            {
                qreal curY = y - shift;
                while (curY < -charH)
                    curY += (totalH + charH * 2.0);

                qreal normY = 1.0 - (curY / totalH);
                qreal distPulse = std::abs(curY - pulseY);
                qreal pulseGlow = qMax<qreal>(0.0, 1.0 - (distPulse / 70.0));

                int charIdx = std::abs(static_cast<int>((curY + c * 37) / charH)) % streamData.length();
                QChar ch = streamData.at(charIdx);

                QColor textColor;
                if ((c + charIdx) % 9 == 0)
                    textColor = QColor(255, 75, 75);
                else if ((c + charIdx) % 5 == 0)
                    textColor = QColor(52, 211, 153);
                else
                    textColor = QColor(0, 245, 255);

                qreal lateralFade = 1.0 - (colX[c] / boundW);
                int alpha = qBound(0, static_cast<int>((normY * 90.0 + pulseGlow * 165.0) * lateralFade), 255);
                textColor.setAlpha(alpha);

                painter.setPen(textColor);
                painter.drawText(QPointF(colX[c] - charW / 2.0, curY), QString(ch));
            }
        }
    }

private:
    qreal m_phase;
};

int main(int argc, char **argv)
{
    int exitCode;
    QApplication app(argc, argv);

#ifdef Q_OS_UNIX
    installUnixSignalHandlers(app);
#endif

    QLockFile updateLock(lockFilePath(QStringLiteral("adskiller_v1_update.lock")));
    updateLock.setStaleLockTime(0);
    if (!updateLock.tryLock(0))
    {
#ifdef Q_OS_UNIX
        cleanupUnixSignalHandlers();
#endif
        return EXIT_FAILURE;
    }
    updateLock.unlock();

    if (!checkout())
    {
#ifdef Q_OS_UNIX
        cleanupUnixSignalHandlers();
#endif
        return EXIT_FAILURE;
    }

    QLockFile lockFile(lockFilePath(QStringLiteral("adskiller_v1.lock")));
    lockFile.setStaleLockTime(0);
    if (!lockFile.tryLock(100))
    {
        QLocalSocket socket;
        socket.connectToServer(InstanceServerName);
        if (socket.waitForConnected(500))
        {
            socket.write(ShowCommandPipe);
            socket.flush();
            socket.waitForBytesWritten(500);
            socket.disconnectFromServer();
        }
#ifdef Q_OS_UNIX
        cleanupUnixSignalHandlers();
#endif
        return EXIT_SUCCESS;
    }

    QLocalServer::removeServer(InstanceServerName);
    QLocalServer ipcServer;
    ipcServer.listen(InstanceServerName);

    QWidget *banner = createBanner();

    ThemeManager::instance()->apply(
        AppSetting::themeIndex() == ThemeScheme::Light ? ThemeManager::Theme::Light : ThemeManager::Theme::Dark);

    MainWindow *w = new MainWindow;
    MainWindow::current = w;
    w->app = &app;

    QObject::connect(&ipcServer, &QLocalServer::newConnection, &app, [&ipcServer, &w]() {
        while (QLocalSocket *client = ipcServer.nextPendingConnection())
        {
            QObject::connect(client, &QLocalSocket::readyRead, client, [client, &w]() {
                const QString cmd = QString::fromLatin1(client->readAll()).trimmed();
                if (w)
                {
                    if (cmd == ShowCommandPipe)
                    {
                        w->showNormal();
                        w->raise();
                        w->activateWindow();
                    }
                    else if (cmd == HideCommandPipe)
                    {
                        w->hide();
                    }
                }
            });
            QObject::connect(client, &QLocalSocket::disconnected, client, &QObject::deleteLater);
        }
    });

    QTimer::singleShot(3000, [&]() {
        if (w)
        {
            QScreen *screen = QGuiApplication::screenAt(QCursor::pos());
            if (!screen)
                screen = QGuiApplication::primaryScreen();
            if (screen)
            {
                QRect screenGeo = screen->availableGeometry();
                int x = qMax(screenGeo.x(), screenGeo.x() + (screenGeo.width() - w->width()) / 2);
                int y = qMax(screenGeo.y(), screenGeo.y() + (screenGeo.height() - w->height()) / 2);
                w->move(x, y);
            }
            w->show();
        }
        if (banner)
        {
            dismissBanner(banner);
            banner = nullptr;
        }
    });

    exitCode = app.exec();
    ipcServer.close();
    QLocalServer::removeServer(InstanceServerName);
    if (w != nullptr)
        delete w;
    lockFile.unlock();
#ifdef Q_OS_UNIX
    cleanupUnixSignalHandlers();
#endif
    return exitCode;
}

bool checkout()
{
    QDir qdir;
    QString adbfile = AdbExecutableFilename();
    if (!qdir.exists(adbfile))
    {
        qDebug() << "Adb not found";
        return false;
    }
    return true;
}

QWidget *createBanner()
{
    QWidget *banner = new QWidget;
    banner->setWindowFlags(Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::Tool);
    banner->setAttribute(Qt::WA_TranslucentBackground);
    banner->setCursor(Qt::WaitCursor);
    banner->setStyleSheet("background: transparent;");

    QPixmap pixmap(":/resources/banner");
    QLabel *lab = new QLabel(banner);

    QScreen *screen = QGuiApplication::screenAt(QCursor::pos());
    if (!screen)
    {
        screen = QGuiApplication::primaryScreen();
    }

    QRect screenGeo = screen ? screen->availableGeometry() : QRect(0, 0, 1920, 1080);

    if (!pixmap.isNull())
    {
        int maxH = static_cast<int>(screenGeo.height() * 0.80);
        if (pixmap.height() > maxH && maxH > 200)
        {
            pixmap = pixmap.scaledToHeight(maxH, Qt::SmoothTransformation);
        }
        lab->setPixmap(pixmap);
        banner->setFixedSize(pixmap.size());
    }
    else
    {
        banner->setFixedSize(500, 478);
    }

    lab->setGeometry(0, 0, banner->width(), banner->height());

    auto *streamOverlay = new CyberStreamOverlay(banner);
    streamOverlay->setGeometry(0, 0, banner->width(), banner->height());
    streamOverlay->raise();

    int targetX = qMax(screenGeo.x(), screenGeo.x() + (screenGeo.width() - banner->width()) / 2);
    int targetY = qMax(screenGeo.y(), screenGeo.y() + (screenGeo.height() - banner->height()) / 2);
    banner->move(targetX, targetY);

    banner->show();

    return banner;
}

void dismissBanner(QWidget *banner)
{
    if (!banner)
        return;

    banner->close();
    banner->deleteLater();
}

#include "Main.moc"