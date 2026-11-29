// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/masktable.h"

#include <QMainWindow>
#include <QSet>
#include <QStringList>
#include <QVector>

#include <memory>

class QAction;
class QEvent;
class QCheckBox;
class QDragEnterEvent;
class QDropEvent;
class QCloseEvent;
class QLabel;
class QLineEdit;
class QProgressBar;
class QPushButton;
class QTableWidget;
class QThread;
class DecryptWorker;
class OutputPathDelegate;

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

    // Adds files and directories (directories are scanned recursively).
    void addPaths(const QStringList &paths);

    bool isBusy() const { return m_busy; }

protected:
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dropEvent(QDropEvent *event) override;
    void closeEvent(QCloseEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private slots:
    void addFiles();
    void addFolder();
    void removeSelected();
    void clearList();
    void browseOutputDir();
    void startDecrypt();
    void cancelDecrypt();
    void onFileStarted(int index, const QString &fileName);
    void onFileProgress(int index, int percent);
    void onFileFinished(int index, bool ok, const QString &message, const QString &outputPath);
    void onAllFinished(int successCount, int failureCount, qint64 elapsedMs);
    void openOutputLocation(const QString &path);
    void showAbout();
    void showLicenses();

private:
    void createActions();
    void createMenus();
    void createWidgets();
    void loadMask();
    void loadSettings();
    void saveSettings();
    void appendPath(const QString &path);
    int pendingCount() const;
    void setBusy(bool busy);
    void updateStartEnabled();

    std::shared_ptr<const kgm::MaskTable> m_mask;

    QTableWidget *m_table = nullptr;
    QLineEdit *m_outputEdit = nullptr;
    QLineEdit *m_qishuiKey = nullptr;
    QPushButton *m_browseButton = nullptr;
    QCheckBox *m_useSourceDir = nullptr;
    QCheckBox *m_overwrite = nullptr;
    QProgressBar *m_progress = nullptr;
    QLabel *m_status = nullptr;
    QPushButton *m_startButton = nullptr;
    QPushButton *m_cancelButton = nullptr;

    QAction *m_addFilesAction = nullptr;
    QAction *m_addFolderAction = nullptr;
    QAction *m_removeSelectedAction = nullptr;
    QAction *m_clearAction = nullptr;
    QAction *m_quitAction = nullptr;
    QAction *m_aboutAction = nullptr;
    QAction *m_licenseAction = nullptr;
    QAction *m_aboutQtAction = nullptr;

    OutputPathDelegate *m_outputDelegate = nullptr;
    QThread *m_thread = nullptr;
    DecryptWorker *m_worker = nullptr;
    QVector<int> m_activeRows;
    QSet<QString> m_knownPaths;
    int m_activeDone = 0;
    bool m_busy = false;
    bool m_cancelRequested = false;
};
