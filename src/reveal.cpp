// SPDX-License-Identifier: GPL-3.0-or-later
#include "reveal.h"

#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QProcessEnvironment>
#include <QStandardPaths>
#include <QUrl>

#if defined(AUDIODEDRM_HAVE_DBUS)
#include <QDBusConnection>
#include <QDBusMessage>
#endif

#if defined(Q_OS_LINUX)
namespace {

bool startDetached(const QString &program, const QStringList &arguments)
{
    QProcess process;
    process.setProgram(program);
    process.setArguments(arguments);
    // Do not leak a test/offscreen QPA platform into the file manager process.
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.remove(QStringLiteral("QT_QPA_PLATFORM"));
    process.setProcessEnvironment(environment);
    return process.startDetached();
}

QString preferredFileManager()
{
    static const QString manager = [] {
        QProcess process;
        process.setProgram(QStringLiteral("xdg-mime"));
        process.setArguments({QStringLiteral("query"), QStringLiteral("default"),
                              QStringLiteral("inode/directory")});
        process.start();
        if (!process.waitForFinished(1500))
            return QString();
        return QString::fromUtf8(process.readAllStandardOutput()).trimmed();
    }();
    return manager;
}

bool revealWithPreferredManager(const QString &path)
{
    const QString manager = preferredFileManager().toLower();
    struct Candidate
    {
        const char *key;
        const char *executable;
        QStringList arguments;
    };
    const QList<Candidate> candidates = {
        {"dolphin", "dolphin", {QStringLiteral("--select"), path}},
        {"nautilus", "nautilus", {QStringLiteral("--select"), path}},
        {"nemo", "nemo", {path}},
        {"thunar", "thunar", {path}},
        {"pcmanfm", "pcmanfm", {path}},
    };
    for (const Candidate &candidate : candidates) {
        if (!manager.contains(QLatin1String(candidate.key)))
            continue;
        const QString executable = QStandardPaths::findExecutable(
            QString::fromLatin1(candidate.executable));
        if (!executable.isEmpty() && startDetached(executable, candidate.arguments))
            return true;
    }
    return false;
}

} // namespace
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
#elif defined(Q_OS_LINUX)
    if (info.exists() && revealWithPreferredManager(info.absoluteFilePath()))
        return true;

#if defined(AUDIODEDRM_HAVE_DBUS)
    if (info.exists() && QDBusConnection::sessionBus().isConnected()) {
        const QString uri = QUrl::fromLocalFile(info.absoluteFilePath()).toString();
        QDBusMessage message = QDBusMessage::createMethodCall(
            QStringLiteral("org.freedesktop.FileManager1"),
            QStringLiteral("/org/freedesktop/FileManager1"),
            QStringLiteral("org.freedesktop.FileManager1"), QStringLiteral("ShowItems"));
        message << QStringList{uri} << QString();
        const QDBusMessage reply =
            QDBusConnection::sessionBus().call(message, QDBus::Block, 3000);
        if (reply.type() == QDBusMessage::ReplyMessage)
            return true;
    }
#endif
#endif

    const QDir directory = info.exists() ? info.absoluteDir() : QFileInfo(path).absoluteDir();
    if (!directory.exists())
        return false;
    if (QDesktopServices::openUrl(QUrl::fromLocalFile(directory.absolutePath())))
        return true;
#if defined(Q_OS_LINUX)
    return startDetached(QStringLiteral("xdg-open"), {directory.absolutePath()});
#else
    return false;
#endif
}
