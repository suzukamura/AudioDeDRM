// SPDX-License-Identifier: GPL-3.0-or-later
#include "application.h"

#include <QFileOpenEvent>
#include <QUrl>

Application::Application(int &argc, char **argv) : QApplication(argc, argv) {}

void Application::setFileOpenHandler(std::function<void(const QStringList &)> handler)
{
    m_handler = std::move(handler);
}

void Application::flushPendingFiles()
{
    if (m_pending.isEmpty() || !m_handler)
        return;
    const QStringList pending = m_pending;
    m_pending.clear();
    m_handler(pending);
}

bool Application::event(QEvent *event)
{
    if (event->type() == QEvent::FileOpen) {
        auto *openEvent = static_cast<QFileOpenEvent *>(event);
        QString file = openEvent->file();
        if (file.isEmpty())
            file = openEvent->url().toLocalFile();
        if (!file.isEmpty()) {
            if (m_handler)
                m_handler(QStringList{file});
            else
                m_pending << file;
            return true;
        }
    }
    return QApplication::event(event);
}
