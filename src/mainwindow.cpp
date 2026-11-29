// SPDX-License-Identifier: GPL-3.0-or-later
#include "mainwindow.h"

#include "appicon.h"
#include "core/kgmdecryptor.h"
#include "decryptworker.h"
#include "reveal.h"
#include "maskloader.h"
#include "outputdelegate.h"
#include "pathutils.h"

#include <QAction>
#include <QApplication>
#include <QBrush>
#include <QCheckBox>
#include <QCloseEvent>
#include <QColor>
#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QDirIterator>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFont>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QMimeData>
#include <QMouseEvent>
#include <QPalette>
#include <QPixmap>
#include <QProgressBar>
#include <QPushButton>
#include <QSettings>
#include <QStandardPaths>
#include <QStatusBar>
#include <QStyle>
#include <QTabWidget>
#include <QTableWidget>
#include <QTextBrowser>
#include <QThread>
#include <QToolBar>
#include <QUrl>
#include <QVBoxLayout>
#include <QWidget>

#include <algorithm>
#include <functional>
#include <string>

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent)
{
    setWindowTitle(tr("音频解锁工具"));
    setWindowIcon(makeAppIcon());
    setAcceptDrops(true);
    setMinimumSize(780, 500);
    resize(1020, 660);

    createActions();
    createWidgets();
    createMenus();
    loadMask();
    loadSettings();
    updateStartEnabled();

    m_status->setText(tr("就绪 · 将 KGM / NCM / QMC / 汽水文件拖入窗口，或点击“添加文件”"));
}

MainWindow::~MainWindow()
{
    if (m_thread && m_thread->isRunning()) {
        if (m_worker)
            m_worker->requestCancel();
        m_thread->quit();
        if (!m_thread->wait(5000)) {
            m_thread->terminate();
            m_thread->wait();
        }
    }
}

void MainWindow::createActions()
{
    m_addFilesAction = new QAction(style()->standardIcon(QStyle::SP_DialogOpenButton),
                                   tr("添加文件"), this);
    m_addFilesAction->setShortcut(QKeySequence::Open);
    m_addFilesAction->setStatusTip(tr("选择要解锁的音频文件"));

    m_addFolderAction = new QAction(style()->standardIcon(QStyle::SP_DirOpenIcon),
                                    tr("添加文件夹"), this);
    m_addFolderAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+O")));
    m_addFolderAction->setStatusTip(tr("递归扫描文件夹中的 KGM / NCM / QMC / 汽水文件"));

    m_removeSelectedAction = new QAction(style()->standardIcon(QStyle::SP_TrashIcon),
                                         tr("移除选中"), this);
    m_removeSelectedAction->setShortcut(QKeySequence::Delete);
    m_removeSelectedAction->setShortcutContext(Qt::WidgetWithChildrenShortcut);
    addAction(m_removeSelectedAction);

    m_clearAction = new QAction(tr("清空列表"), this);
    m_quitAction = new QAction(tr("退出"), this);
    m_quitAction->setShortcut(QKeySequence::Quit);
    m_quitAction->setMenuRole(QAction::QuitRole);
    m_aboutAction = new QAction(tr("关于 AudioDeDRM"), this);
    m_aboutAction->setMenuRole(QAction::AboutRole);
    m_licenseAction = new QAction(tr("许可证与第三方声明"), this);
    m_aboutQtAction = new QAction(tr("关于 Qt"), this);
    m_aboutQtAction->setMenuRole(QAction::AboutQtRole);

    connect(m_addFilesAction, &QAction::triggered, this, &MainWindow::addFiles);
    connect(m_addFolderAction, &QAction::triggered, this, &MainWindow::addFolder);
    connect(m_removeSelectedAction, &QAction::triggered, this, &MainWindow::removeSelected);
    connect(m_clearAction, &QAction::triggered, this, &MainWindow::clearList);
    connect(m_quitAction, &QAction::triggered, this, &QWidget::close);
    connect(m_aboutAction, &QAction::triggered, this, &MainWindow::showAbout);
    connect(m_licenseAction, &QAction::triggered, this, &MainWindow::showLicenses);
    connect(m_aboutQtAction, &QAction::triggered, this, [] { QApplication::aboutQt(); });
}

void MainWindow::createWidgets()
{
    auto *toolbar = addToolBar(tr("工具栏"));
    toolbar->setObjectName(QStringLiteral("mainToolBar"));
    toolbar->setMovable(false);
    toolbar->setFloatable(false);
    toolbar->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    toolbar->addAction(m_addFilesAction);
    toolbar->addAction(m_addFolderAction);
    toolbar->addSeparator();
    toolbar->addAction(m_removeSelectedAction);
    toolbar->addAction(m_clearAction);

    auto *central = new QWidget(this);
    auto *layout = new QVBoxLayout(central);
    layout->setContentsMargins(14, 12, 14, 12);
    layout->setSpacing(10);

    m_table = new QTableWidget(0, 4, central);
    m_table->setHorizontalHeaderLabels(
        {tr("文件"), tr("大小"), tr("状态"), tr("输出位置")});
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Interactive);
    m_table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    m_table->setColumnWidth(0, 300);
    m_table->horizontalHeader()->setHighlightSections(false);
    m_table->verticalHeader()->setVisible(false);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setAlternatingRowColors(true);
    m_table->setShowGrid(false);
    m_table->setTextElideMode(Qt::ElideMiddle);
    m_table->setWordWrap(false);
    m_table->setMouseTracking(true);
    m_outputDelegate = new OutputPathDelegate(this);
    m_table->setItemDelegateForColumn(3, m_outputDelegate);
    m_table->viewport()->installEventFilter(this);
    connect(m_outputDelegate, &OutputPathDelegate::openRequested, this,
            &MainWindow::openOutputLocation);
    layout->addWidget(m_table, 1);

    auto *outputRow = new QHBoxLayout;
    outputRow->setSpacing(8);
    outputRow->addWidget(new QLabel(tr("输出目录："), central));
    m_outputEdit = new QLineEdit(central);
    m_outputEdit->setPlaceholderText(tr("选择解密后音频的保存位置"));
    m_outputEdit->setClearButtonEnabled(true);
    outputRow->addWidget(m_outputEdit, 1);
    m_browseButton = new QPushButton(tr("浏览…"), central);
    outputRow->addWidget(m_browseButton);
    m_useSourceDir = new QCheckBox(tr("与源文件同目录"), central);
    m_useSourceDir->setChecked(true);
    outputRow->addWidget(m_useSourceDir);
    layout->addLayout(outputRow);

    auto *keyRow = new QHBoxLayout;
    keyRow->setSpacing(8);
    keyRow->addWidget(new QLabel(tr("汽水密钥："), central));
    m_qishuiKey = new QLineEdit(central);
    m_qishuiKey->setPlaceholderText(
        tr("PlayAuth 或 32 位 hex；留空则读取文件旁 .key / .playauth"));
    m_qishuiKey->setClearButtonEnabled(true);
    m_qishuiKey->setToolTip(
        tr("汽水音乐每个文件通常需要不同密钥。批量处理时可为每个文件放置同名 .key 文件。"));
    keyRow->addWidget(m_qishuiKey, 1);
    layout->addLayout(keyRow);

    auto *actionRow = new QHBoxLayout;
    actionRow->setSpacing(8);
    m_overwrite = new QCheckBox(tr("覆盖同名文件"), central);
    actionRow->addWidget(m_overwrite);
    actionRow->addStretch(1);
    m_progress = new QProgressBar(central);
    m_progress->setRange(0, 1000);
    m_progress->setValue(0);
    m_progress->setTextVisible(true);
    m_progress->setFormat(QStringLiteral("%p%"));
    m_progress->setToolTip(tr("总体解密进度"));
    m_progress->setFixedWidth(220);
    actionRow->addWidget(m_progress);
    m_startButton = new QPushButton(tr("开始解锁"), central);
    m_startButton->setMinimumWidth(112);
    m_cancelButton = new QPushButton(tr("取消"), central);
    m_cancelButton->setEnabled(false);
    actionRow->addWidget(m_startButton);
    actionRow->addWidget(m_cancelButton);
    layout->addLayout(actionRow);

    m_status = new QLabel(central);
    m_status->setWordWrap(true);
    m_status->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout->addWidget(m_status);

    setCentralWidget(central);

    auto *licenseLabel =
        new QLabel(tr("GPL-3.0-or-later · Qt %1").arg(QString::fromLatin1(qVersion())), this);
    licenseLabel->setToolTip(tr("本程序以 GNU GPL v3 或更高版本发布。\n"
                                "KGM/NCM/QMC 算法来自 unlock-music；汽水算法来自 qishui-decrypt-tool（均为 MIT）。"));
    statusBar()->addPermanentWidget(licenseLabel);

    connect(m_browseButton, &QPushButton::clicked, this, &MainWindow::browseOutputDir);
    connect(m_startButton, &QPushButton::clicked, this, &MainWindow::startDecrypt);
    connect(m_cancelButton, &QPushButton::clicked, this, &MainWindow::cancelDecrypt);
    connect(m_useSourceDir, &QCheckBox::toggled, this, [this](bool checked) {
        const bool enableCustom = !checked && !m_busy;
        m_outputEdit->setEnabled(enableCustom);
        m_browseButton->setEnabled(enableCustom);
    });
    connect(m_outputEdit, &QLineEdit::textChanged, this, [this] { updateStartEnabled(); });
}

void MainWindow::createMenus()
{
    auto *fileMenu = menuBar()->addMenu(tr("文件(&F)"));
    fileMenu->addAction(m_addFilesAction);
    fileMenu->addAction(m_addFolderAction);
    fileMenu->addSeparator();
    fileMenu->addAction(m_removeSelectedAction);
    fileMenu->addAction(m_clearAction);
    fileMenu->addSeparator();
    fileMenu->addAction(m_quitAction);

    auto *helpMenu = menuBar()->addMenu(tr("帮助(&H)"));
    helpMenu->addAction(m_licenseAction);
    helpMenu->addAction(m_aboutAction);
    helpMenu->addAction(m_aboutQtAction);
}

void MainWindow::loadMask()
{
    std::string error;
    m_mask = loadEmbeddedMask(&error);
    if (!m_mask) {
        const QString message = QString::fromStdString(error);
        m_status->setText(tr("错误：%1").arg(message));
        QMessageBox::critical(this, tr("初始化失败"),
                              tr("无法加载内置 KGM 解码表：%1").arg(message));
    }
}

void MainWindow::loadSettings()
{
    QSettings settings;
    settings.beginGroup(QStringLiteral("MainWindow"));
    restoreGeometry(settings.value(QStringLiteral("geometry")).toByteArray());
    m_useSourceDir->setChecked(settings.value(QStringLiteral("useSourceDir"), true).toBool());
    m_outputEdit->setText(settings.value(QStringLiteral("outputDir")).toString());
    m_overwrite->setChecked(settings.value(QStringLiteral("overwrite"), false).toBool());
    settings.endGroup();

    if (m_outputEdit->text().isEmpty() && !m_useSourceDir->isChecked()) {
        m_outputEdit->setText(QStandardPaths::writableLocation(QStandardPaths::MusicLocation));
    }
    const bool customOutput = !m_useSourceDir->isChecked();
    m_outputEdit->setEnabled(customOutput);
    m_browseButton->setEnabled(customOutput);
}

void MainWindow::saveSettings()
{
    QSettings settings;
    settings.beginGroup(QStringLiteral("MainWindow"));
    settings.setValue(QStringLiteral("geometry"), saveGeometry());
    settings.setValue(QStringLiteral("useSourceDir"), m_useSourceDir->isChecked());
    settings.setValue(QStringLiteral("outputDir"), m_outputEdit->text());
    settings.setValue(QStringLiteral("overwrite"), m_overwrite->isChecked());
    settings.endGroup();
}

void MainWindow::addFiles()
{
    if (m_busy)
        return;

    const QString patterns = QStringLiteral(
        "*.kgm *.kgma *.vpr *.kpm *.kgm.* *.kgma.* *.vpr.* *.kpm.* "
        "*.ncm *.qmc0 *.qmc2 *.qmc3 *.qmcflac *.qmcogg *.tkm "
        "*.mflac *.mflac0 *.mgg *.mgg0 *.mgg1 *.mggl *.bkcmp3 *.bkcflac *.bkcogg "
        "*.bin *.mp4 *.m4a");
    const QStringList files = QFileDialog::getOpenFileNames(
        this, tr("选择加密音频"), QString(),
        tr("加密音频 (%1);;所有文件 (*)").arg(patterns));
    if (!files.isEmpty())
        addPaths(files);
}

void MainWindow::addFolder()
{
    if (m_busy)
        return;
    const QString directory =
        QFileDialog::getExistingDirectory(this, tr("选择包含加密音频的文件夹"));
    if (!directory.isEmpty())
        addPaths({directory});
}

void MainWindow::addPaths(const QStringList &paths)
{
    if (m_busy || paths.isEmpty())
        return;

    const int before = m_table->rowCount();
    for (const QString &path : paths) {
        const QFileInfo info(path);
        if (info.isDir()) {
            QStringList found;
            QDirIterator iterator(path, QDir::Files | QDir::NoDotAndDotDot,
                                  QDirIterator::Subdirectories);
            while (iterator.hasNext()) {
                const QString filePath = iterator.next();
                if (util::hasSupportedSuffix(QFileInfo(filePath).fileName()))
                    found << filePath;
            }
            std::sort(found.begin(), found.end(), [](const QString &a, const QString &b) {
                return QString::localeAwareCompare(a, b) < 0;
            });
            for (const QString &file : found)
                appendPath(file);
        } else if (info.isFile()) {
            appendPath(path);
        }
    }

    const int added = m_table->rowCount() - before;
    if (added > 0) {
        m_status->setText(
            tr("已添加 %1 个文件，共 %2 个待处理").arg(added).arg(pendingCount()));
    } else if (!paths.isEmpty()) {
        m_status->setText(tr("没有找到可添加的音频文件"));
    }
    updateStartEnabled();
}

void MainWindow::appendPath(const QString &path)
{
    const QFileInfo info(path);
    if (!info.isFile())
        return;

    const QString absolute = info.canonicalFilePath().isEmpty() ? info.absoluteFilePath()
                                                                : info.canonicalFilePath();
    if (m_knownPaths.contains(absolute))
        return;
    m_knownPaths.insert(absolute);

    const int row = m_table->rowCount();
    m_table->insertRow(row);

    auto *nameItem = new QTableWidgetItem(info.fileName());
    nameItem->setData(Qt::UserRole, absolute);
    nameItem->setToolTip(absolute);
    m_table->setItem(row, 0, nameItem);

    auto *sizeItem = new QTableWidgetItem(QLocale().formattedDataSize(info.size()));
    sizeItem->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_table->setItem(row, 1, sizeItem);

    auto *statusItem = new QTableWidgetItem(tr("待处理"));
    statusItem->setData(Qt::UserRole + 1, false);
    m_table->setItem(row, 2, statusItem);

    auto *outputItem = new QTableWidgetItem();
    m_table->setItem(row, 3, outputItem);
}

void MainWindow::removeSelected()
{
    if (m_busy)
        return;

    QVector<int> rows;
    const QModelIndexList selected = m_table->selectionModel()->selectedRows();
    rows.reserve(selected.size());
    for (const QModelIndex &index : selected)
        rows << index.row();
    std::sort(rows.begin(), rows.end(), std::greater<int>());

    for (int row : rows) {
        if (auto *item = m_table->item(row, 0))
            m_knownPaths.remove(item->data(Qt::UserRole).toString());
        m_table->removeRow(row);
    }
    updateStartEnabled();
    m_status->setText(tr("列表中共有 %1 个文件").arg(m_table->rowCount()));
}

void MainWindow::clearList()
{
    if (m_busy)
        return;
    m_table->setRowCount(0);
    m_knownPaths.clear();
    m_progress->setValue(0);
    m_status->setText(tr("列表已清空"));
    updateStartEnabled();
}

void MainWindow::browseOutputDir()
{
    const QString directory =
        QFileDialog::getExistingDirectory(this, tr("选择输出目录"), m_outputEdit->text());
    if (!directory.isEmpty()) {
        m_outputEdit->setText(directory);
        m_useSourceDir->setChecked(false);
    }
}

void MainWindow::startDecrypt()
{
    if (m_busy)
        return;

    if (!m_mask) {
        QMessageBox::critical(this, tr("无法开始"), tr("内置解码表未加载，无法解密。"));
        return;
    }

    QVector<int> rows;
    QStringList files;
    for (int row = 0; row < m_table->rowCount(); ++row) {
        auto *statusItem = m_table->item(row, 2);
        if (!statusItem || statusItem->data(Qt::UserRole + 1).toBool())
            continue;
        rows << row;
        files << m_table->item(row, 0)->data(Qt::UserRole).toString();
    }

    if (files.isEmpty()) {
        QMessageBox::information(this, tr("没有待处理文件"), tr("所有文件都已处理完成。"));
        return;
    }

    const bool useSource = m_useSourceDir->isChecked();
    const QString outputDir = m_outputEdit->text().trimmed();
    if (!useSource) {
        if (outputDir.isEmpty()) {
            QMessageBox::warning(this, tr("缺少输出目录"), tr("请先选择输出目录。"));
            m_outputEdit->setFocus();
            return;
        }
        QDir directory(outputDir);
        if (!directory.exists() && !QDir().mkpath(outputDir)) {
            QMessageBox::critical(this, tr("无法创建目录"),
                                  tr("无法创建输出目录：\n%1").arg(outputDir));
            return;
        }
    }

    m_activeRows = rows;
    m_activeDone = 0;
    m_cancelRequested = false;
    m_progress->setValue(0);

    for (int row : rows) {
        auto *statusItem = m_table->item(row, 2);
        statusItem->setText(tr("等待中…"));
        statusItem->setData(Qt::UserRole + 1, false);
        statusItem->setToolTip(QString());
        statusItem->setForeground(QBrush());
        auto *outputItem = m_table->item(row, 3);
        outputItem->setText(QString());
        outputItem->setData(Qt::UserRole, QString());
        outputItem->setToolTip(QString());
    }

    setBusy(true);
    m_status->setText(tr("准备解密 %1 个文件…").arg(files.size()));

    m_worker = new DecryptWorker(m_mask);
    m_thread = new QThread(this);
    m_worker->moveToThread(m_thread);

    DecryptWorker *worker = m_worker;
    const bool overwrite = m_overwrite->isChecked();
    const QString qishuiKey = m_qishuiKey->text().trimmed();
    connect(m_thread, &QThread::started, worker,
            [worker, files, outputDir, useSource, overwrite, qishuiKey] {
                worker->run(files, outputDir, useSource, overwrite, qishuiKey);
            });
    connect(worker, &DecryptWorker::fileStarted, this, &MainWindow::onFileStarted);
    connect(worker, &DecryptWorker::fileProgress, this, &MainWindow::onFileProgress);
    connect(worker, &DecryptWorker::fileFinished, this, &MainWindow::onFileFinished);
    connect(worker, &DecryptWorker::finished, this, &MainWindow::onAllFinished);
    connect(worker, &DecryptWorker::finished, m_thread, &QThread::quit);
    connect(m_thread, &QThread::finished, worker, &QObject::deleteLater);
    connect(m_thread, &QThread::finished, this, [this] {
        m_thread->deleteLater();
        m_thread = nullptr;
        m_worker = nullptr;
        m_activeRows.clear();
        setBusy(false);
        updateStartEnabled();
    });

    m_thread->start();
}

void MainWindow::cancelDecrypt()
{
    if (!m_busy)
        return;
    m_cancelRequested = true;
    if (m_worker)
        m_worker->requestCancel();
    m_cancelButton->setEnabled(false);
    m_status->setText(tr("正在取消，请稍候…"));
}

void MainWindow::onFileStarted(int index, const QString &fileName)
{
    const int row = m_activeRows.value(index, -1);
    if (row < 0)
        return;
    if (auto *statusItem = m_table->item(row, 2))
        statusItem->setText(tr("解密中…"));
    m_status->setText(tr("正在解密 %1 / %2：%3")
                          .arg(m_activeDone + 1)
                          .arg(m_activeRows.size())
                          .arg(fileName));
    m_table->scrollToItem(m_table->item(row, 0), QAbstractItemView::PositionAtCenter);
}

void MainWindow::onFileProgress(int index, int percent)
{
    const int row = m_activeRows.value(index, -1);
    if (row < 0)
        return;
    if (auto *statusItem = m_table->item(row, 2))
        statusItem->setText(tr("解密中 %1%").arg(percent));
    if (!m_activeRows.isEmpty()) {
        const double overall = (m_activeDone + percent / 100.0) / m_activeRows.size();
        m_progress->setValue(std::clamp(static_cast<int>(overall * 1000), 0, 1000));
    }
}

void MainWindow::onFileFinished(int index, bool ok, const QString &message,
                                const QString &outputPath)
{
    const int row = m_activeRows.value(index, -1);
    if (row < 0)
        return;

    auto *statusItem = m_table->item(row, 2);
    auto *outputItem = m_table->item(row, 3);
    if (!statusItem || !outputItem)
        return;

    if (ok) {
        statusItem->setText(tr("完成"));
        statusItem->setData(Qt::UserRole + 1, true);
        statusItem->setForeground(QColor(0x2E, 0x7D, 0x32));
        statusItem->setToolTip(QString());
        outputItem->setText(QDir::toNativeSeparators(outputPath));
        outputItem->setData(Qt::UserRole, outputPath);
        outputItem->setToolTip(outputPath + QLatin1Char('\n')
                              + tr("点击右侧文件夹图标打开所在位置"));
    } else {
        const bool cancelled = message == tr("已取消");
        statusItem->setText(cancelled ? tr("已取消") : tr("失败"));
        statusItem->setData(Qt::UserRole + 1, false);
        statusItem->setForeground(QColor(0xC6, 0x28, 0x28));
        statusItem->setToolTip(message);
        outputItem->setText(cancelled ? QString() : tr("—"));
        outputItem->setData(Qt::UserRole, QString());
        outputItem->setToolTip(message);
    }

    ++m_activeDone;
}

void MainWindow::onAllFinished(int successCount, int failureCount, qint64 elapsedMs)
{
    if (m_cancelRequested) {
        m_status->setText(tr("已取消：成功 %1 个，失败 %2 个")
                              .arg(successCount)
                              .arg(failureCount));
    } else {
        m_progress->setValue(1000);
        const QString duration = elapsedMs < 1000
                                     ? tr("%1 毫秒").arg(elapsedMs)
                                     : tr("%1 秒").arg(elapsedMs / 1000.0, 0, 'f', 1);
        m_status->setText(tr("处理完成：成功 %1 个，失败 %2 个，用时 %3")
                              .arg(successCount)
                              .arg(failureCount)
                              .arg(duration));
        if (failureCount > 0)
            m_status->setText(m_status->text() + tr("。失败原因见“状态”列的悬停提示。"));
    }

    for (int row : m_activeRows) {
        if (auto *statusItem = m_table->item(row, 2)) {
            if (statusItem->text() == tr("等待中…"))
                statusItem->setText(tr("待处理"));
        }
    }
}

void MainWindow::setBusy(bool busy)
{
    m_busy = busy;
    m_addFilesAction->setEnabled(!busy);
    m_addFolderAction->setEnabled(!busy);
    m_removeSelectedAction->setEnabled(!busy);
    m_clearAction->setEnabled(!busy);
    m_useSourceDir->setEnabled(!busy);
    m_overwrite->setEnabled(!busy);
    m_qishuiKey->setEnabled(!busy);
    const bool customOutput = !m_useSourceDir->isChecked();
    m_outputEdit->setEnabled(!busy && customOutput);
    m_browseButton->setEnabled(!busy && customOutput);
    m_cancelButton->setEnabled(busy);
    m_startButton->setEnabled(!busy && pendingCount() > 0);
    if (!busy)
        m_cancelRequested = false;
}

void MainWindow::updateStartEnabled()
{
    m_startButton->setEnabled(!m_busy && pendingCount() > 0);
}

int MainWindow::pendingCount() const
{
    int count = 0;
    for (int row = 0; row < m_table->rowCount(); ++row) {
        const auto *item = m_table->item(row, 2);
        if (!item || !item->data(Qt::UserRole + 1).toBool())
            ++count;
    }
    return count;
}

void MainWindow::dragEnterEvent(QDragEnterEvent *event)
{
    if (!m_busy && event->mimeData()->hasUrls())
        event->acceptProposedAction();
    else
        event->ignore();
}

void MainWindow::dropEvent(QDropEvent *event)
{
    if (m_busy) {
        event->ignore();
        return;
    }
    QStringList paths;
    for (const QUrl &url : event->mimeData()->urls()) {
        if (url.isLocalFile())
            paths << url.toLocalFile();
    }
    if (paths.isEmpty()) {
        event->ignore();
        return;
    }
    addPaths(paths);
    event->acceptProposedAction();
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    if (m_thread && m_thread->isRunning()) {
        const auto answer = QMessageBox::question(
            this, tr("退出"), tr("正在解密，确定要退出吗？未完成的文件将被中止。"),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (answer != QMessageBox::Yes) {
            event->ignore();
            return;
        }
        if (m_worker)
            m_worker->requestCancel();
        m_thread->quit();
        if (!m_thread->wait(5000)) {
            m_thread->terminate();
            m_thread->wait();
        }
    }
    saveSettings();
    event->accept();
}

void MainWindow::openOutputLocation(const QString &path)
{
    if (path.isEmpty())
        return;
    if (!revealInFileManager(path))
        m_status->setText(tr("无法打开文件管理器：%1").arg(QDir::toNativeSeparators(path)));
}

bool MainWindow::eventFilter(QObject *watched, QEvent *event)
{
    if (m_table && watched == m_table->viewport()) {
        if (event->type() == QEvent::MouseMove) {
            auto *mouseEvent = static_cast<QMouseEvent *>(event);
            const QPoint position = mouseEvent->position().toPoint();
            const QModelIndex index = m_table->indexAt(position);
            bool overIcon = false;
            if (index.isValid() && index.column() == 3
                && !index.data(Qt::UserRole).toString().isEmpty()) {
                overIcon = OutputPathDelegate::iconRectForCell(m_table->visualRect(index))
                               .contains(position);
            }
            m_table->viewport()->setCursor(overIcon ? Qt::PointingHandCursor
                                                    : Qt::ArrowCursor);
        } else if (event->type() == QEvent::Leave) {
            m_table->viewport()->unsetCursor();
        }
    }
    return QMainWindow::eventFilter(watched, event);
}

void MainWindow::showLicenses()
{
    QDialog dialog(this);
    dialog.setWindowTitle(tr("许可证与第三方声明"));
    dialog.resize(780, 620);

    auto *tabs = new QTabWidget(&dialog);
    auto *notices = new QTextBrowser(tabs);
    auto *gpl = new QTextBrowser(tabs);

    QFile noticesFile(QStringLiteral(":/legal/THIRD_PARTY_NOTICES.md"));
    if (noticesFile.open(QIODevice::ReadOnly))
        notices->setMarkdown(QString::fromUtf8(noticesFile.readAll()));
    else
        notices->setPlainText(tr("无法读取第三方声明资源。"));

    QFile gplFile(QStringLiteral(":/legal/LICENSE"));
    if (gplFile.open(QIODevice::ReadOnly))
        gpl->setPlainText(QString::fromUtf8(gplFile.readAll()));
    else
        gpl->setPlainText(tr("无法读取 GPL 许可证资源。"));

    tabs->addTab(notices, tr("第三方声明"));
    tabs->addTab(gpl, tr("GNU GPL v3"));

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, &dialog);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

    auto *layout = new QVBoxLayout(&dialog);
    layout->addWidget(tabs, 1);
    layout->addWidget(buttons);

    dialog.exec();
}

void MainWindow::showAbout()
{
    QDialog dialog(this);
    dialog.setWindowTitle(tr("关于 AudioDeDRM"));
    dialog.setWindowIcon(makeAppIcon());
    dialog.setMinimumWidth(560);

    auto *outer = new QVBoxLayout(&dialog);
    outer->setContentsMargins(26, 22, 26, 18);
    outer->setSpacing(16);

    auto *header = new QHBoxLayout;
    header->setSpacing(16);
    auto *iconLabel = new QLabel(&dialog);
    iconLabel->setPixmap(makeAppIcon().pixmap(64, 64));
    iconLabel->setFixedSize(64, 64);
    header->addWidget(iconLabel);

    auto *titleBox = new QVBoxLayout;
    titleBox->setSpacing(2);
    auto *title = new QLabel(QStringLiteral("AudioDeDRM"), &dialog);
    QFont titleFont = title->font();
    titleFont.setPointSize(titleFont.pointSize() + 9);
    titleFont.setBold(true);
    title->setFont(titleFont);
    auto *subtitle = new QLabel(
        tr("版本 %1 · Qt %2")
            .arg(QCoreApplication::applicationVersion(), QString::fromLatin1(qVersion())),
        &dialog);
    QPalette subtitlePalette = subtitle->palette();
    subtitlePalette.setColor(QPalette::WindowText,
                             subtitlePalette.color(QPalette::Disabled, QPalette::WindowText));
    subtitle->setPalette(subtitlePalette);
    titleBox->addWidget(title);
    titleBox->addWidget(subtitle);
    titleBox->addStretch();
    header->addLayout(titleBox, 1);
    outer->addLayout(header);

    auto *body = new QLabel(&dialog);
    body->setWordWrap(true);
    body->setTextFormat(Qt::RichText);
    body->setTextInteractionFlags(Qt::TextSelectableByMouse);
    body->setText(tr(
        "<p style=\"margin-top:0\">本软件旨在打破格式垄断，让音频回归纯粹。"
        "我们坚信：你合法购买或获取的数字内容，其所有权理应属于你。</p>"
        "<blockquote style=\"margin-left:8px; margin-right:8px;\"><i>"
        "GNU 创始人理查德·斯托曼认为：“破解 DRM 在道德上是可敬的；"
        "实施 DRM 才是不道德的。”所以在使用本软件时无需带有负罪感。"
        "</i></blockquote>"
        "<p>本软件为自由软件，基于 <b>GPL-3.0</b> 协议开源。"
        "（使用的其他开源解密工具遵循其对应协议）</p>"
        "<p><b>警告：</b>本软件完全免费开源。若你是付费购买的，说明你被骗了！</p>"));
    outer->addWidget(body);
    outer->addStretch(1);

    auto *buttons = new QDialogButtonBox(&dialog);
    auto *licenseButton =
        buttons->addButton(tr("许可证与第三方声明"), QDialogButtonBox::ActionRole);
    buttons->addButton(tr("关闭"), QDialogButtonBox::RejectRole);
    connect(licenseButton, &QPushButton::clicked, this, &MainWindow::showLicenses);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    outer->addWidget(buttons);

    dialog.exec();
}
