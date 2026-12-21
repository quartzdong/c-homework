/**
 * @file photo.h
 * @brief 照片实体以及照片分析结果的声明。
 *
 * Photo 是本项目的核心业务实体。它不继承 QObject，也不直接操作界面，
 * 这样序列化、测试和分类器都可以复用同一份数据。
 */

#ifndef PHOTO_H
#define PHOTO_H

#include <QDateTime>
#include <QSize>
#include <QString>
#include <QVector>

/**
 * @brief 一张图片经过像素分析后得到的特征。
 *
 * 比例都归一化到 0～1，这样不同尺寸的照片可以直接比较；直方图使用
 * 整数计数，保存后也便于在不同机器上得到相同的分类结果。
 */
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

    double brightness;          // 0～255 的平均亮度，仅用于显示和排序。
    double shadowRatio;         // 暗部像素占全部像素的比例。
    double midRatio;            // 中间调像素占比。
    double highRatio;           // 高光像素占比。
    int dominantHue;            // 主色相角度；灰度或低饱和照片记为 -1。
    double averageSaturation;   // 有效彩色像素的平均饱和度。
    quint64 perceptualHash;     // 初版用于相似度分组的 64 位差异哈希。
    QVector<int> hueHistogram;  // 24 个色相桶，每桶覆盖 15°。
    QVector<int> lumaHistogram; // 16 个亮度桶，用于计算影调比例。
    QString dateSource;         // 说明日期来自 EXIF 还是文件时间。
};

/**
 * @brief 一张本地照片的业务表示。
 *
 * 只保存文件地址与分析结果，不保存原图副本。不同照片库通过 id() 引用
 * 同一个 Photo，因此一张照片可以交叉出现在多个库中。
 */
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

    // 这些 setter 是导入流程写入分析结果的入口；写入时会在实现中做边界检查。
    void setFileInfo(qint64 fileSize, const QSize &dimensions, const QDateTime &capturedAt);
    void setFeatures(const PhotoFeatures &features);

    // 路径相等判断会做平台相关的规范化，Windows 下不区分大小写。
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
