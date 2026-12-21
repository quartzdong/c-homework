/**
 * @file libraryitemdelegate.cpp
 * @brief 库名、斜体数量和选中背景的自绘实现。
 */

#include "libraryitemdelegate.h"

#include <QFontMetrics>
#include <QPainter>

LibraryItemDelegate::LibraryItemDelegate(QObject *parent)
    : QStyledItemDelegate(parent)
{
}

void LibraryItemDelegate::paint(QPainter *painter,
                                const QStyleOptionViewItem &option,
                                const QModelIndex &index) const
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);

    QRectF background = option.rect.adjusted(2, 2, -3, -3);
    // 状态背景自行绘制，颜色与左侧导航的整体深色风格保持一致。
    if (option.state & QStyle::State_Selected) {
        painter->setPen(Qt::NoPen);
        painter->setBrush(QColor(QStringLiteral("#315047")));
        painter->drawRoundedRect(background, 6, 6);
        painter->setPen(Qt::NoPen);
        painter->setBrush(QColor(QStringLiteral("#64c4ad")));
        painter->drawRoundedRect(
            QRectF(background.left(), background.top() + 7, 3,
                   background.height() - 14),
            1.5, 1.5);
    } else if (option.state & QStyle::State_MouseOver) {
        painter->setPen(Qt::NoPen);
        painter->setBrush(QColor(QStringLiteral("#303538")));
        painter->drawRoundedRect(background, 6, 6);
    }

    const QString name = index.data(Qt::DisplayRole).toString();
    const QString count = index.data(CountRole).toString();
    const QColor nameColor =
        (option.state & QStyle::State_Selected)
            ? QColor(QStringLiteral("#f3faf7"))
            : QColor(QStringLiteral("#c9cecd"));
    const QColor countColor =
        (option.state & QStyle::State_Selected)
            ? QColor(QStringLiteral("#9ed8ca"))
            : QColor(QStringLiteral("#879b97"));

    // 库名用正常字体；下方只给数字设置 italic，单位“张照片”保持正常字体。
    QFont nameFont = option.font;
    nameFont.setPointSizeF(qMax(9.0, nameFont.pointSizeF()));
    nameFont.setWeight(QFont::DemiBold);
    painter->setFont(nameFont);
    painter->setPen(nameColor);
    const QFontMetrics nameMetrics(nameFont);
    const QRect nameRect(background.left() + 12,
                         background.top() + 7,
                         background.width() - 22,
                         nameMetrics.height());
    painter->drawText(nameRect,
                      Qt::AlignLeft | Qt::AlignVCenter,
                      nameMetrics.elidedText(name, Qt::ElideRight, nameRect.width()));

    QFont numberFont = option.font;
    numberFont.setPointSizeF(qMax(8.0, option.font.pointSizeF() - 1.0));
    numberFont.setItalic(true);
    QFont suffixFont = option.font;
    suffixFont.setPointSizeF(numberFont.pointSizeF());

    const QFontMetrics numberMetrics(numberFont);
    const QFontMetrics suffixMetrics(suffixFont);
    const QString suffix = QStringLiteral(" 张照片");
    const int secondLineTop = background.top() + 25;
    const int baseline = secondLineTop + numberMetrics.ascent();
    int x = background.left() + 12;

    painter->setFont(numberFont);
    painter->setPen(countColor);
    painter->drawText(QPointF(x, baseline), count);
    x += numberMetrics.width(count);

    painter->setFont(suffixFont);
    painter->drawText(QPointF(x, baseline), suffix);

    painter->restore();
}

QSize LibraryItemDelegate::sizeHint(const QStyleOptionViewItem &option,
                                    const QModelIndex &index) const
{
    Q_UNUSED(option)
    Q_UNUSED(index)
    // 固定高度给两行文字留出稳定空间，名称过长时在 paint() 中只省略库名。
    return QSize(0, 54);
}
