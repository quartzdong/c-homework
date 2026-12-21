/**
 * @file aspectratiolabel.h
 * @brief 保持原始宽高比的预览标签。
 */

#ifndef ASPECTRATIOLABEL_H
#define ASPECTRATIOLABEL_H

#include <QLabel>
#include <QPixmap>

/**
 * @brief 随可用空间缩放照片，但不在侧栏中产生横向滚动。
 *
 * QLabel 直接 setPixmap 会以位图尺寸参与布局；若原预览较大，会把整个
 * 信息栏撑宽。该类保存原始位图，只在 paint/layout 阶段生成显示副本。
 */
class AspectRatioLabel : public QLabel
{
public:
    explicit AspectRatioLabel(QWidget *parent = nullptr);

    void setSourcePixmap(const QPixmap &pixmap);
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

protected:
    void resizeEvent(QResizeEvent *event) override;

private:
    void updateScaledPixmap();

    QPixmap m_sourcePixmap;
};

#endif
