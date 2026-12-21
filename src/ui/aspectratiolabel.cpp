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
    QLabel::resizeEvent(event);
    updateScaledPixmap();
}

void AspectRatioLabel::updateScaledPixmap()
{
    if (m_sourcePixmap.isNull() || width() <= 0 || height() <= 0) {
        clear();
        return;
    }

    const QSize targetSize(qMax(1, width() - 12), qMax(1, height() - 12));
    QLabel::setPixmap(
        m_sourcePixmap.scaled(targetSize,
                              Qt::KeepAspectRatio,
                              Qt::SmoothTransformation));
}
