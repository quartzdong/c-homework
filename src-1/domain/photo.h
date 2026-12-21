#ifndef PHOTO_H
#define PHOTO_H

#include <QDateTime>
#include <QSize>
#include <QString>
#include <QVector>

struct PhotoFeatures
{
    PhotoFeatures(double brightnessValue = 0.0,
                  double shadow = 0.0,
                  double mid = 0.0,
                  double high = 0.0)
        : brightness(brightnessValue),
          shadowRatio(shadow),
          midRatio(mid),
          highRatio(high),
          dominantHue(-1),
          averageSaturation(0.0),
          perceptualHash(0)
    {
    }

    double brightness;
    double shadowRatio;
    double midRatio;
    double highRatio;
    int dominantHue;
    double averageSaturation;
    quint64 perceptualHash;
    QVector<int> hueHistogram;
    QVector<int> lumaHistogram;
    QString dateSource;
};

class Photo
{
public:
    Photo();
    explicit Photo(const QString &path);
    Photo(const QString &id, const QString &path);

    QString id() const;
    QString path() const;
    QString fileName() const;
    qint64 fileSize() const;
    QSize dimensions() const;
    QDateTime capturedAt() const;
    PhotoFeatures features() const;
    QString dateSource() const;

    void setFileInfo(qint64 fileSize, const QSize &dimensions, const QDateTime &capturedAt);
    void setFeatures(const PhotoFeatures &features);

    bool isFileAvailable() const;
    bool hasSamePathAs(const QString &otherPath) const;
    static QString normalizedPath(const QString &path);
    static bool pathsEqual(const QString &first, const QString &second);

private:
    QString m_id;
    QString m_path;
    qint64 m_fileSize;
    QSize m_dimensions;
    QDateTime m_capturedAt;
    PhotoFeatures m_features;
};

#endif
