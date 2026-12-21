/**
 * @file aspectratiolabel.cpp
 * @brief 预览图片的自适应缩放实现。
 */

#include "aspectratiolabel.h"

#include <QResizeEvent>

AspectRatioLabel::AspectRatioLabel(QWidget *parent)
    : QLabel(parent)
{
    setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
}

void AspectRatioLabel::setSourcePixmap(const QPixmap &pixmap)
{
    m_sourcePixmap = pixmap;
    updateScaledPixmap();
}

QSize AspectRatioLabel::sizeHint() const
{
    return QSize(320, 260);
}

QSize AspectRatioLabel::minimumSizeHint() const
{
    return QSize(0, 240);
}

void AspectRatioLabel::resizeEvent(QResizeEvent *event)
{
    // 线框布局改变宽度后立即重算显示位图；只重算副本，不修改 m_sourcePixmap。
    QLabel::resizeEvent(event);
    updateScaledPixmap();
}

void AspectRatioLabel::updateScaledPixmap()
{
    // 控件尚未完成首次布局时 width/height 可能为 0；先跳过，等 resizeEvent 再绘制。
    if (m_sourcePixmap.isNull() || width() <= 0 || height() <= 0) {
        clear();
        return;
    }

    // 留出 12 像素作为边框与内边距，KeepAspectRatio 保证人物和风景不变形。
    const QSize targetSize(qMax(1, width() - 12), qMax(1, height() - 12));
    QLabel::setPixmap(
        m_sourcePixmap.scaled(targetSize,
                              Qt::KeepAspectRatio,
                              Qt::SmoothTransformation));
}
