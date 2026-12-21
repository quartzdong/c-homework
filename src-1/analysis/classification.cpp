/**
 * @file classification.cpp
 * @brief 将 PhotoFeatures 转换为可浏览分类目录的规则实现。
 *
 * 阈值不是随意与界面写在一起的：影调、色调的分类规则集中在业务层，
 * 单元测试可以直接构造 PhotoFeatures 验证边界。
 */

#include "classification.h"

#include <QMap>
#include <QVector>

#include <algorithm>

namespace {

int hammingDistance(quint64 first, quint64 second)
{
    // 逐位清除 1 可避免遍历 64 位，汉明距离越小表示两张图结构越接近。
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
    // 只用哈希会把不同颜色的近似构图误认作相同；再用色相直方图差作第二判据。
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
    // 先看三种影调是否有一类明显占多数，再处理分布较均衡的情况。
    // 这样一张隐约偏亮但高光并不集中的照片，不会被平均值误导为“高调”。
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

    // 剩余情况用“最占优势的区间”作确定性的兜底判断。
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
    // 低饱和照片按“中性色”处理；否则用主色相落入的区间表示整体色温倾向。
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
    // 返回“目录名 → 照片 ID 列表”的结构，视图层即可直接建立分类树。
    for (const Photo &photo : photos) {
        result[photoBrightnessCategory(photo)].append(photo.id());
    }
    // QMap 会按分类名称排序；界面仍把它当作“目录 → 成员”的原始分组数据。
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
    // 每个分类器都保持相同的返回约定，因此窗口可以通过抽象基类统一调用。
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
        // 初版只使用文件修改日期，界面中的 dateSource 会明确显示来源。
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

    // 先按路径排序，使分组顺序不受 QHash 遍历或界面排序影响，重复运行结果一致。
    QList<Photo> ordered = photos;
    std::sort(ordered.begin(), ordered.end(), [](const Photo &first, const Photo &second) {
        return first.path().compare(second.path(), Qt::CaseInsensitive) < 0;
    });

    QVector<QStringList> groups;
    QVector<Photo> representatives;
    for (const Photo &photo : ordered) {
        // 每组只保留一个代表照片。新照片与某组代表同时满足哈希阈值和颜色
        // 阈值时归入该组，避免两两比较造成 O(n²) 全部展开。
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
        // 只有一张的组不命名为“相似组”，直接折入“独立照片”，减少空分类。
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

