/**
 * @file libraryitemdelegate.h
 * @brief 照片库侧边栏条目的自绘代理。
 */

#ifndef LIBRARYITEMDELEGATE_H
#define LIBRARYITEMDELEGATE_H

#include <QStyledItemDelegate>

/**
 * @brief 分开绘制库名和“数字 + 张照片”两行文字。
 *
 * 需求要求数量数字使用斜体，而普通 QListWidgetItem 只能给整个条目设置
 * 一种字体。因此保留列表数据，只替换条目的绘制方式。
 */
class LibraryItemDelegate : public QStyledItemDelegate
{
public:
    static const int CountRole = Qt::UserRole + 10;

    explicit LibraryItemDelegate(QObject *parent = nullptr);

    void paint(QPainter *painter,
               const QStyleOptionViewItem &option,
               const QModelIndex &index) const override;
    QSize sizeHint(const QStyleOptionViewItem &option,
                   const QModelIndex &index) const override;
};

#endif
