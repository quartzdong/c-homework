#ifndef ASPECTRATIOLABEL_H
#define ASPECTRATIOLABEL_H

#include <QLabel>
#include <QPixmap>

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
