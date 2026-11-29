// SPDX-License-Identifier: GPL-3.0-or-later
#include "appicon.h"
#include "application.h"
#include "cli.h"
#include "mainwindow.h"

#include <QApplication>
#include <QDialog>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QTimer>
#include <QWidget>

#include <cstdio>

#ifndef AUDIODEDRM_VERSION
#define AUDIODEDRM_VERSION "0.2.0"
#endif

int main(int argc, char *argv[])
{
    QCoreApplication::setOrganizationName(QStringLiteral("AudioDeDRM"));
    QCoreApplication::setOrganizationDomain(QStringLiteral("audiodedrm.local"));
    QCoreApplication::setApplicationName(QStringLiteral("AudioDeDRM"));
    QCoreApplication::setApplicationVersion(QStringLiteral(AUDIODEDRM_VERSION));

    QStringList arguments;
    arguments.reserve(argc - 1);
    for (int i = 1; i < argc; ++i)
        arguments << QString::fromLocal8Bit(argv[i]);

    const bool commandLineMode =
        arguments.contains(QStringLiteral("--cli")) || arguments.contains(QStringLiteral("-h"))
        || arguments.contains(QStringLiteral("--help"))
        || arguments.contains(QStringLiteral("-V")) || arguments.contains(QStringLiteral("--version"));
    if (commandLineMode) {
        QCoreApplication app(argc, argv);
        return runCli(arguments);
    }

    Application app(argc, argv);
    // The software name stays AudioDeDRM (QCoreApplication::setApplicationName).
    // Keep the display name empty so the compositor does not append it to the
    // user-facing window title "音频解锁工具".
    QApplication::setApplicationDisplayName(QString());
    // Do not call setDesktopFileName(): without an installed .desktop file Qt's
    // portal registration fails with "App info not found for 'audiodedrm'".
    // The desktop file installed by CMake / install.sh provides app identity.
    app.setWindowIcon(makeAppIcon());

    bool smokeTest = false;
    bool smokeAbout = false;
    bool autoStart = false;
    QString screenshotPath;
    QStringList initialFiles;
    for (int i = 0; i < arguments.size(); ++i) {
        const QString &argument = arguments.at(i);
        if (argument == QLatin1String("--smoke-test")) {
            smokeTest = true;
        } else if (argument == QLatin1String("--smoke-about")) {
            smokeAbout = true;
        } else if (argument == QLatin1String("--auto-start")) {
            autoStart = true;
        } else if (argument == QLatin1String("--screenshot") && i + 1 < arguments.size()) {
            screenshotPath = arguments.at(++i);
        } else if (!argument.startsWith(QLatin1Char('-'))) {
            initialFiles << argument;
        }
    }

    MainWindow window;
    app.setFileOpenHandler([&window](const QStringList &files) {
        window.addPaths(files);
        window.show();
        window.raise();
        window.activateWindow();
    });
    if (!initialFiles.isEmpty())
        window.addPaths(initialFiles);
    app.flushPendingFiles();
    window.show();

    if (smokeAbout) {
        QTimer::singleShot(300, &window, [&window, screenshotPath] {
            QTimer::singleShot(600, [screenshotPath] {
                QWidget *modal = QApplication::activeModalWidget();
                if (!modal) {
                    for (QWidget *candidate : QApplication::topLevelWidgets()) {
                        if (candidate->isVisible() && qobject_cast<QDialog *>(candidate)) {
                            modal = candidate;
                            break;
                        }
                    }
                }
                if (modal) {
                    if (!screenshotPath.isEmpty()) {
                        const bool saved = modal->grab().save(screenshotPath);
                        std::fprintf(stderr, "about screenshot %s: %s\n",
                                     qPrintable(screenshotPath), saved ? "ok" : "failed");
                    }
                    modal->close();
                }
                QCoreApplication::quit();
            });
            QMetaObject::invokeMethod(&window, "showAbout");
        });
        return app.exec();
    }

    if (smokeTest) {
        static bool startRequested = false;
        static QElapsedTimer runTimer;
        QElapsedTimer watchdog;
        watchdog.start();
        auto *timer = new QTimer(&window);
        timer->setInterval(150);
        QObject::connect(timer, &QTimer::timeout, &window, [&, timer] {
            if (autoStart) {
                const bool settled = startRequested && !window.isBusy()
                                     && runTimer.elapsed() > 500;
                if (settled) {
                    timer->stop();
                    if (!screenshotPath.isEmpty())
                        std::fprintf(stderr, "screenshot %s: %s\n", qPrintable(screenshotPath),
                                     window.grab().save(screenshotPath) ? "ok" : "failed");
                    std::fprintf(stderr, "smoke test: decrypt run finished\n");
                    QCoreApplication::quit();
                    return;
                }
                if (watchdog.elapsed() > 20000) {
                    std::fprintf(stderr, "smoke test: timeout waiting for worker\n");
                    timer->stop();
                    QCoreApplication::exit(3);
                    return;
                }
                return;
            }

            if (watchdog.elapsed() < 700)
                return;
            timer->stop();
            if (!screenshotPath.isEmpty())
                std::fprintf(stderr, "screenshot %s: %s\n", qPrintable(screenshotPath),
                             window.grab().save(screenshotPath) ? "ok" : "failed");
            std::fprintf(stderr, "smoke test: window ready\n");
            QCoreApplication::quit();
        });
        timer->start();

        if (autoStart) {
            QTimer::singleShot(150, &window, [&window] {
                startRequested = true;
                runTimer.start();
                QMetaObject::invokeMethod(&window, "startDecrypt");
            });
        }
    }

    return app.exec();
}
