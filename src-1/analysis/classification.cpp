#include "classification.h"

#include <QMap>
#include <QVector>

#include <algorithm>

namespace {

int hammingDistance(quint64 first, quint64 second)
{
    quint64 value = first ^ second;
    int distance = 0;
    while (value != 0) {
        value &= value - 1;
        ++distance;
    }
    return distance;
}

double hueHistogramDistance(const Photo &first, const Photo &second)
{
    const QVector<int> firstHistogram = first.features().hueHistogram;
    const QVector<int> secondHistogram = second.features().hueHistogram;
    if (firstHistogram.isEmpty() || secondHistogram.isEmpty()) {
        return 0.0;
    }

    const int count = qMin(firstHistogram.size(), secondHistogram.size());
    double firstTotal = 0.0;
    double secondTotal = 0.0;
    double difference = 0.0;
    for (int index = 0; index < count; ++index) {
        firstTotal += firstHistogram.at(index);
        secondTotal += secondHistogram.at(index);
        difference += qAbs(firstHistogram.at(index) - secondHistogram.at(index));
    }
    const double denominator = firstTotal + secondTotal;
    return denominator <= 0.0 ? 0.0 : difference / denominator;
}

} // namespace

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

QString SimilarityClassifier::id() const
{
    return QStringLiteral("similarity");
}

QString SimilarityClassifier::displayName() const
{
    return QStringLiteral("相似度");
}

QMap<QString, QStringList> SimilarityClassifier::classify(const QList<Photo> &photos) const
{
    if (photos.isEmpty()) {
        return QMap<QString, QStringList>();
    }

    QList<Photo> ordered = photos;
    std::sort(ordered.begin(), ordered.end(), [](const Photo &first, const Photo &second) {
        return first.path().compare(second.path(), Qt::CaseInsensitive) < 0;
    });

    QVector<QStringList> groups;
    QVector<Photo> representatives;
    for (const Photo &photo : ordered) {
        int targetGroup = -1;
        for (int index = 0; index < representatives.size(); ++index) {
            const Photo &representative = representatives.at(index);
            const int distance = hammingDistance(photo.features().perceptualHash,
                                                 representative.features().perceptualHash);
            const double colorDistance = hueHistogramDistance(photo, representative);
            if (distance <= 8 && colorDistance <= 0.35) {
                targetGroup = index;
                break;
            }
        }

        if (targetGroup < 0) {
            groups.append(QStringList());
            representatives.append(photo);
            targetGroup = groups.size() - 1;
        }
        groups[targetGroup].append(photo.id());
    }

    QMap<QString, QStringList> result;
    int similarGroupNumber = 0;
    QStringList independent;
    for (const QStringList &group : groups) {
        if (group.size() < 2) {
            independent.append(group);
        } else {
            ++similarGroupNumber;
            result.insert(QStringLiteral("相似组 %1").arg(similarGroupNumber, 2, 10, QLatin1Char('0')),
                          group);
        }
    }
    if (!independent.isEmpty()) {
        result.insert(QStringLiteral("独立照片"), independent);
    }
    return result;
}

