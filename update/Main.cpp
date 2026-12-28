#include <iostream>
#include <utility>

#include <QApplication>
#include <QLockFile>
#include <QStandardPaths>

#include "UpdateManager.h"
#include "Begin.h"
#include "UpdateWindow.h"

static QString lockFilePath(const QString &name)
{
    QString dir = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    if (dir.isEmpty())
        dir = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
    return QDir(dir).filePath(name);
}

int startProcessDownload(QApplication &app, QString &workDir, bool simulate);

int main(int argc, char **argv)
{
    QApplication a(argc, argv);

    QLockFile appLock(lockFilePath(QStringLiteral("adskiller_v1.lock")));
    appLock.setStaleLockTime(0);
    int waitAppCloseRetries = 20;
    while (!appLock.tryLock(0) && --waitAppCloseRetries > 0)
    {
        QThread::msleep(500);
    }
    if (appLock.isLocked())
        appLock.unlock();

    QLockFile updateLock(lockFilePath(QStringLiteral("adskiller_v1_update.lock")));
    updateLock.setStaleLockTime(0);
    if (!updateLock.tryLock(100))
    {
        return 1;
    }

    QCommandLineParser parser;
    parser.setApplicationDescription("AdsKiller update manager " + QString(APPVERSION));
    parser.addHelpOption();

    QCommandLineOption dirOption("dir", "AdsKiller work dir", "work directory");
    parser.addOption(dirOption);

    QCommandLineOption execOption("exec", "Run program after update", "program");
    parser.addOption(execOption);

    QCommandLineOption simulateOption("simulate", "Simulate update without downloading");
    parser.addOption(simulateOption);

    parser.process(a);

    QString workDir = QApplication::applicationDirPath();
    if (parser.isSet(dirOption))
    {
        QDir dir(parser.value(dirOption));
        workDir = QDir::cleanPath(dir.absolutePath());
    }

    const bool simulate = parser.isSet(simulateOption);
    const auto hasMainBinary = [](const QString &dirPath) -> bool {
        const QDir d(dirPath);
        return d.exists("adskiller.exe") || d.exists("adskiller.exe.old") || d.exists("adskiller");
    };

    if (!simulate && !hasMainBinary(workDir))
    {
        qDebug() << "Update manager require adskiller.exe in target directory";
        return 1;
    }

    QString validatedExecPath;
    if (parser.isSet(execOption))
    {
        const QFileInfo execInfo(parser.value(execOption));
        const QString execDir = QDir::cleanPath(execInfo.absolutePath());
        const QString targetDir = QDir::cleanPath(QDir(workDir).absolutePath());
        const QString exeName = execInfo.fileName();
        const bool allowedName = (exeName.compare(QLatin1String("adskiller.exe"), Qt::CaseInsensitive) == 0)
                                 || (exeName == QLatin1String("adskiller"));

        if (!execInfo.exists() || !execInfo.isFile() || execDir != targetDir || !allowedName)
        {
            qDebug() << "Program file is not exists or not permitted";
            return 1;
        }
        validatedExecPath = execInfo.absoluteFilePath();
    }

    int exitCode = startProcessDownload(a, workDir, simulate);
    updateLock.unlock();
    if (exitCode == 0 && !simulate && !validatedExecPath.isEmpty())
        QProcess::startDetached(validatedExecPath, QStringList(), workDir);
    return exitCode;
}

int startProcessDownload(QApplication &app, QString &workDir, bool simulate)
{
    int exitCode = 1;
    UpdateManager manager;
    manager.setSimulate(simulate);
    UpdateWindow window;
    QThread downloadThread;

    manager.moveToThread(&downloadThread);
    QObject::connect(&downloadThread, &QThread::started, &manager, [&]() {
        QDir existDir(workDir);
        std::pair<QList<FetchResult>, int> result = manager.fetch();
        if (result.second < 0)
            return;
        result = manager.filter_by(existDir.path(), result.first);
        if (result.second < 0)
            return;
        if (manager.downloadAll(existDir.path(), result.first) < 0)
            return;
    });

    QTimer *progressUpdateTimer = new QTimer(&window);
    progressUpdateTimer->setInterval(100);
    progressUpdateTimer->setSingleShot(false);

    quint64 lastDownloadedBytes = 0;

    QObject::connect(
        progressUpdateTimer,
        &QTimer::timeout,
        [&, progressUpdateTimer]() // capture timer explicitly to prevent shadowing warnings
        {
            DownloadStatus downloads;
            QString lastErr;
            int status;
            lastErr = manager.getLastError(&status);
            if (status < 0)
            {
                window.setProgress(0, 0);
                window.setText("Download fails.\n" + lastErr);
                progressUpdateTimer->stop();
                window.delayPush(3000, [&]() {
                    window.close();
                    app.quit();
                });
                return;
            }
            double v1, v2;
            downloads = manager.downloadStatus();

            quint64 diffBytes = 0;
            if (downloads.totalDownloadedBytes > lastDownloadedBytes)
                diffBytes = downloads.totalDownloadedBytes - lastDownloadedBytes;
            quint64 speed = diffBytes * 10; // timer is 100ms, so x10 for bytes/sec
            lastDownloadedBytes = downloads.totalDownloadedBytes;

            auto formatBytes = [](quint64 bytes) -> QString {
                if (bytes > 1024 * 1024)
                    return QString::number(bytes / (1024.0 * 1024.0), 'f', 1) + " MB";
                if (bytes > 1024)
                    return QString::number(bytes / 1024.0, 'f', 1) + " KB";
                return QString::number(bytes) + " B";
            };

            v1 = downloads.currentDownloadBytes;
            v1 /= std::max<quint64>(downloads.currentMaxDownloadBytes, 1u);
            if (manager.finishSuccess.load())
            {
                progressUpdateTimer->stop();
                if (downloads.maxDownloads == 0)
                    window.setText("Update is not required.");
                else
                    window.setText("Complete.\nClosing.");
                window.delayPush(1200, [&app, &window]() {
                    window.close();
                    app.quit();
                });
                v1 = 1.0F;
                v2 = 1.0F;
            }
            else
            {
                v2 = static_cast<double>(downloads.totalDownloadedBytes)
                     / std::max<quint64>(downloads.totalDownloadBytes, 1u);
            }
            window.setProgress(static_cast<int>(v1 * 100), static_cast<int>(v2 * 100));

            int blocks = static_cast<int>(v2 * 100);
            if (blocks > 100)
                blocks = 100;

            QString stats
                = QString("Скорость: <b>%1/s</b><br>Загружено: %2 / %3<br>Осталось: %4<br>Блоков: <b>%5 / 100</b>")
                      .arg(
                          formatBytes(speed),
                          formatBytes(downloads.totalDownloadedBytes),
                          formatBytes(downloads.totalDownloadBytes),
                          formatBytes(
                              downloads.totalDownloadBytes > downloads.totalDownloadedBytes
                                  ? downloads.totalDownloadBytes - downloads.totalDownloadedBytes
                                  : 0),
                          QString::number(blocks));
            window.setStats(stats);
            if (!downloads.currentStatus.isEmpty())
                window.setText(QString("Download %1/%2: %3")
                                   .arg(
                                       QString::number(downloads.downloadStep),
                                       QString::number(downloads.maxDownloads),
                                       downloads.currentStatus));
        });

    progressUpdateTimer->start();
    window.setProgress(0, 0);
    window.setText("Start download...");
    window.show();
    downloadThread.start();
    exitCode = app.exec();
    manager.stop();

    downloadThread.quit();
    downloadThread.wait();

    if (manager.finishSuccess)
        exitCode = 0;
    else
        exitCode |= 2;

    return exitCode;
}
