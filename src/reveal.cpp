// SPDX-License-Identifier: GPL-3.0-or-later
#include "reveal.h"

#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QUrl>

#if defined(AUDIODEDRM_HAVE_DBUS)
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusMessage>
#endif

bool revealInFileManager(const QString &path)
{
    const QFileInfo info(path);

#if defined(Q_OS_WIN)
    if (info.exists()) {
        const QStringList arguments = {QStringLiteral("/select,")
                                       + QDir::toNativeSeparators(info.absoluteFilePath())};
        if (QProcess::startDetached(QStringLiteral("explorer.exe"), arguments))
            return true;
    }
#elif defined(Q_OS_MACOS)
    if (info.exists()) {
        if (QProcess::startDetached(QStringLiteral("open"),
                                    QStringList{QStringLiteral("-R"), info.absoluteFilePath()}))
            return true;
    }
#elif defined(AUDIODEDRM_HAVE_DBUS)
    if (info.exists() && QDBusConnection::sessionBus().isConnected()) {
        QDBusInterface fileManager(QStringLiteral("org.freedesktop.FileManager1"),
                                   QStringLiteral("/org/freedesktop/FileManager1"),
                                   QStringLiteral("org.freedesktop.FileManager1"),
                                   QDBusConnection::sessionBus());
        fileManager.setTimeout(3000);
        if (fileManager.isValid()) {
            const QString uri = QUrl::fromLocalFile(info.absoluteFilePath()).toString();
            const QDBusMessage reply = fileManager.call(QStringLiteral("ShowItems"),
                                                        QStringList{uri}, QString());
            if (reply.type() == QDBusMessage::ReplyMessage)
                return true;
        }
    }
#endif

    const QDir directory = info.exists() ? info.absoluteDir() : QFileInfo(path).absoluteDir();
    if (!directory.exists())
        return false;
    return QDesktopServices::openUrl(QUrl::fromLocalFile(directory.absolutePath()));
}
