// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QApplication>
#include <QStringList>

#include <functional>

// QApplication that hands macOS "open with" events to the main window.
class Application : public QApplication
{
public:
    Application(int &argc, char **argv);

    void setFileOpenHandler(std::function<void(const QStringList &)> handler);
    void flushPendingFiles();

protected:
    bool event(QEvent *event) override;

private:
    std::function<void(const QStringList &)> m_handler;
    QStringList m_pending;
};
