// SPDX-License-Identifier: GPL-3.0-or-later
#include "outputdelegate.h"

#include <QApplication>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QStyle>
#include <QStyleOptionViewItem>

namespace {
constexpr int kIconSize = 18;
constexpr int kRightMargin = 8;
constexpr int kLeftMargin = 8;
constexpr int kGap = 8;
} // namespace

OutputPathDelegate::OutputPathDelegate(QObject *parent) : QStyledItemDelegate(parent) {}

QRect OutputPathDelegate::iconRectForCell(const QRect &cellRect)
{
    const int top = cellRect.top() + (cellRect.height() - kIconSize) / 2;
    return QRect(cellRect.right() - kRightMargin - kIconSize, top, kIconSize, kIconSize);
}

void OutputPathDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option,
                               const QModelIndex &index) const
{
    QStyleOptionViewItem opt = option;
    initStyleOption(&opt, index);

    const QString text = index.data(Qt::DisplayRole).toString();
    const QString path = index.data(Qt::UserRole).toString();

    // Let the style paint the row background/selection without the text.
    opt.text.clear();
    QStyle *style = opt.widget ? opt.widget->style() : QApplication::style();
    style->drawControl(QStyle::CE_ItemViewItem, &opt, painter, opt.widget);

    if (text.isEmpty())
        return;

    const bool selected = (opt.state & QStyle::State_Selected) != 0;
    const bool enabled = (opt.state & QStyle::State_Enabled) != 0;
    const QPalette::ColorGroup group = enabled ? QPalette::Normal : QPalette::Disabled;
    const QPalette::ColorRole textRole = selected ? QPalette::HighlightedText : QPalette::Text;

    const QRect iconRect = iconRectForCell(opt.rect);
    const QRect textRect = opt.rect.adjusted(kLeftMargin, 0,
                                             -(kIconSize + kGap + kRightMargin), 0);
    const QString elided =
        opt.fontMetrics.elidedText(text, Qt::ElideMiddle, textRect.width());

    painter->save();
    painter->setFont(opt.font);
    painter->setPen(opt.palette.color(group, textRole));
    painter->drawText(textRect, Qt::AlignVCenter | Qt::AlignLeft, elided);

    if (!path.isEmpty()) {
        const QColor accent(0x2F, 0x6F, 0xEB);
        const QColor glyph = selected ? opt.palette.color(group, QPalette::HighlightedText)
                                      : accent;

        painter->save();
        painter->setRenderHint(QPainter::Antialiasing, true);

        if (opt.state & QStyle::State_MouseOver) {
            QColor hover = accent;
            hover.setAlpha(40);
            painter->setPen(Qt::NoPen);
            painter->setBrush(hover);
            painter->drawRoundedRect(QRectF(iconRect).adjusted(-3, -3, 3, 3), 4, 4);
        }

        // Small folder glyph, drawn instead of a theme icon so it stays legible
        // at 18 px and in both light and dark palettes.
        const qreal left = iconRect.left() + 2.0;
        const qreal top = iconRect.top() + 4.5;
        const qreal right = iconRect.right() - 1.0;
        const qreal bottom = iconRect.bottom() - 2.5;

        QPainterPath folder;
        folder.moveTo(left, bottom);
        folder.lineTo(left, top + 1.5);
        folder.quadTo(left, top, left + 1.5, top);
        folder.lineTo(left + 5.5, top);
        folder.lineTo(left + 7.0, top + 2.0);
        folder.lineTo(right - 1.5, top + 2.0);
        folder.quadTo(right, top + 2.0, right, top + 3.5);
        folder.lineTo(right, bottom - 1.5);
        folder.quadTo(right, bottom, right - 1.5, bottom);
        folder.lineTo(left + 1.5, bottom);
        folder.quadTo(left, bottom, left, bottom - 1.5);
        folder.closeSubpath();

        QColor fill = glyph;
        fill.setAlpha(30);
        painter->setPen(QPen(glyph, 1.3, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        painter->setBrush(fill);
        painter->drawPath(folder);
        painter->restore();
    }
    painter->restore();
}

bool OutputPathDelegate::editorEvent(QEvent *event, QAbstractItemModel *model,
                                     const QStyleOptionViewItem &option,
                                     const QModelIndex &index)
{
    if (event->type() == QEvent::MouseButtonRelease) {
        auto *mouseEvent = static_cast<QMouseEvent *>(event);
        if (mouseEvent->button() == Qt::LeftButton
            && iconRectForCell(option.rect).contains(mouseEvent->position().toPoint())) {
            const QString path = index.data(Qt::UserRole).toString();
            if (!path.isEmpty()) {
                emit openRequested(path);
                return true;
            }
        }
    }
    return QStyledItemDelegate::editorEvent(event, model, option, index);
}
