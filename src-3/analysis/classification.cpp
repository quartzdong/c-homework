/**
 * @file classification.cpp
 * @brief 将 PhotoFeatures 转换为可浏览分类目录的规则实现。
 *
 * 阈值不是随意与界面写在一起的：影调、色调的分类规则集中在业务层，
 * 单元测试可以直接构造 PhotoFeatures 验证边界。
 */

#include "classification.h"

#include <QMap>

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

