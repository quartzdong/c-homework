#include "classification.h"

#include <QMap>

QString photoBrightnessCategory(const Photo &photo)
{
    const PhotoFeatures features = photo.features();
    if (features.highRatio >= 0.55) {
        return QStringLiteral("高调（亮）");
    }
    if (features.shadowRatio >= 0.55) {
        return QStringLiteral("低调（暗）");
    }
    if (features.midRatio >= 0.50) {
        return QStringLiteral("中调");
    }

    if (features.highRatio >= features.shadowRatio
        && features.highRatio >= features.midRatio) {
        return QStringLiteral("高调（亮）");
    }
    if (features.shadowRatio >= features.midRatio) {
        return QStringLiteral("低调（暗）");
    }
    return QStringLiteral("中调");
}

QString photoColorCategory(const Photo &photo)
{
    const PhotoFeatures features = photo.features();
    if (features.dominantHue < 0 || features.averageSaturation < 0.12) {
        return QStringLiteral("中性色");
    }

    const int hue = features.dominantHue;
    if (hue < 75 || hue >= 330) {
        return QStringLiteral("暖色");
    }
    if (hue < 165) {
        return QStringLiteral("绿色");
    }
    if (hue < 255) {
        return QStringLiteral("冷色");
    }
    return QStringLiteral("紫色");
}

QString BrightnessClassifier::id() const
{
    return QStringLiteral("brightness");
}

QString BrightnessClassifier::displayName() const
{
    return QStringLiteral("影调");
}

QMap<QString, QStringList> BrightnessClassifier::classify(const QList<Photo> &photos) const
{
    QMap<QString, QStringList> result;
    for (const Photo &photo : photos) {
        result[photoBrightnessCategory(photo)].append(photo.id());
    }
    return result;
}

QString ColorToneClassifier::id() const
{
    return QStringLiteral("color");
}

QString ColorToneClassifier::displayName() const
{
    return QStringLiteral("色调");
}

QMap<QString, QStringList> ColorToneClassifier::classify(const QList<Photo> &photos) const
{
    QMap<QString, QStringList> result;
    for (const Photo &photo : photos) {
        result[photoColorCategory(photo)].append(photo.id());
    }
    return result;
}

QString DateClassifier::id() const
{
    return QStringLiteral("date");
}

QString DateClassifier::displayName() const
{
    return QStringLiteral("日期");
}

QMap<QString, QStringList> DateClassifier::classify(const QList<Photo> &photos) const
{
    QMap<QString, QStringList> result;
    for (const Photo &photo : photos) {
        const QString category = photo.capturedAt().isValid()
            ? photo.capturedAt().toString(QStringLiteral("yyyy年MM月"))
            : QStringLiteral("未知日期");
        result[category].append(photo.id());
    }
    return result;
}

