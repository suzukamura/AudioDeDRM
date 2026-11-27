// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QStyledItemDelegate>

// Draws the output path and a clickable folder button at the right edge of the
// cell.  The full path is stored in Qt::UserRole so the displayed text can be
// elided independently.
class OutputPathDelegate : public QStyledItemDelegate
{
    Q_OBJECT
public:
    explicit OutputPathDelegate(QObject *parent = nullptr);

    void paint(QPainter *painter, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override;
    bool editorEvent(QEvent *event, QAbstractItemModel *model,
                     const QStyleOptionViewItem &option, const QModelIndex &index) override;

    static QRect iconRectForCell(const QRect &cellRect);

signals:
    void openRequested(const QString &path);
};
