/**
 * @file photoanalyzer.cpp
 * @brief 图片像素分析的具体实现。
 *
 * 处理过程有意先缩小图片：分类关注的是整体影调和色调，不需要扫描数百万
 * 像素。限制最长边为 320 像素可以在保持视觉趋势的同时显著缩短导入等待。
 */

#include "photoanalyzer.h"

#include <QFileInfo>
#include <QImage>
#include <QImageReader>

#include <algorithm>
#include <cmath>

namespace {

struct Hsv
{
    double hue;
    double saturation;
    double value;
};

Hsv rgbToHsv(int red, int green, int blue)
{
    // 自行完成 RGB→HSV，避免为每个像素创建 QColor 对象带来的额外开销。
    const double r = red / 255.0;
    const double g = green / 255.0;
    const double b = blue / 255.0;
    const double maximum = std::max(r, std::max(g, b));
    const double minimum = std::min(r, std::min(g, b));
    const double delta = maximum - minimum;

    Hsv result;
    result.value = maximum;
    result.saturation = maximum <= 0.0 ? 0.0 : delta / maximum;
    result.hue = 0.0;

    // 灰阶像素没有可定义的色相，返回 saturation=0 后由调用方排除。
    if (delta <= 0.000001) {
        return result;
    }

    // 根据最大颜色通道选择 0°/120°/240° 附近的公式，最后归一到 [0, 360)。
    if (maximum == r) {
        result.hue = 60.0 * std::fmod((g - b) / delta, 6.0);
    } else if (maximum == g) {
        result.hue = 60.0 * (((b - r) / delta) + 2.0);
    } else {
        result.hue = 60.0 * (((r - g) / delta) + 4.0);
    }

    if (result.hue < 0.0) {
        result.hue += 360.0;
    }
    return result;
}

quint64 differenceHash(const QImage &image)
{
    // dHash 缩到 9×8 后比较每行相邻像素的明暗，共得到 64 个比特。
    // 它对缩放和轻微压缩不敏感，同时实现足够简单，适合作为相似分组特征。
    const QImage resized = image.scaled(9, 8, Qt::IgnoreAspectRatio,
                                        Qt::SmoothTransformation)
                               .convertToFormat(QImage::Format_RGB32);
    quint64 hash = 0;
    int bitIndex = 0;
    for (int y = 0; y < resized.height(); ++y) {
        const QRgb *line = reinterpret_cast<const QRgb *>(resized.constScanLine(y));
        for (int x = 0; x < resized.width() - 1; ++x) {
            const int left = qGray(line[x]);
            const int right = qGray(line[x + 1]);
            if (left > right) {
                hash |= (quint64(1) << bitIndex);
            }
            ++bitIndex;
        }
    }
    return hash;
}

} // namespace

Photo PhotoAnalyzer::analyze(const QString &filePath, QString *errorMessage)
{
    if (errorMessage) {
        // 调用方经常重复使用同一个错误字符串；进入分析时先清空，避免上次错误残留。
        errorMessage->clear();
    }
    Photo photo(filePath);
    QImageReader reader(filePath);
    reader.setAutoTransform(true);
    const QImage source = reader.read();
    // 先完成解码并判断空图，后面的像素统计就不需要处理损坏文件。
    if (source.isNull()) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("无法读取图片：%1").arg(reader.errorString());
        }
        return photo;
    }

    const QFileInfo fileInfo(filePath);
    QDateTime capturedAt = fileInfo.lastModified();
    if (!capturedAt.isValid()) {
        // 极少数文件系统无法提供时间，回退到当前时间保证日期分类仍可工作。
        capturedAt = QDateTime::currentDateTime();
    }
    photo.setFileInfo(fileInfo.size(), source.size(), capturedAt);

    // 使用 320 像素分析副本，不修改用户原图；KeepAspectRatio 防止拉伸影响亮度分布。
    QImage image = source;
    if (image.width() > 320 || image.height() > 320) {
        image = image.scaled(320, 320, Qt::KeepAspectRatio,
                             Qt::SmoothTransformation);
    }
    // 统一色彩格式后才可以用 constScanLine 和 qRed/qGreen/qBlue 逐像素读取。
    image = image.convertToFormat(QImage::Format_RGB32);

    PhotoFeatures features;
    features.hueHistogram.fill(0, 24);
    features.lumaHistogram.fill(0, 16);
    features.dateSource = QStringLiteral("文件日期");
    features.perceptualHash = differenceHash(image);

    double brightnessSum = 0.0;
    double saturationSum = 0.0;
    qint64 coloredPixelCount = 0;
    qint64 pixelCount = 0;

    for (int y = 0; y < image.height(); ++y) {
        const QRgb *line = reinterpret_cast<const QRgb *>(image.constScanLine(y));
        for (int x = 0; x < image.width(); ++x) {
            const QRgb pixel = line[x];
            const int red = qRed(pixel);
            const int green = qGreen(pixel);
            const int blue = qBlue(pixel);
            // 采用 ITU-R BT.709 系数计算感知亮度。人眼对绿色最敏感，所以绿色
            // 权重最高；qBound 防止浮点舍入产生 256 或负值。
            const int luminance = qBound(
                0, qRound(0.2126 * red + 0.7152 * green + 0.0722 * blue), 255);

            brightnessSum += luminance;
            int luminanceBin = luminance * 16 / 256;
            if (luminanceBin > 15) {
                // 与后面主色相桶一样显式夹紧上界，防止计算误差造成数组越界。
                luminanceBin = 15;
            }
            // 亮度直方图固定为 16 桶，后面再归并为暗、中、亮三个业务区间。
            features.lumaHistogram[luminanceBin] += 1;

            const Hsv hsv = rgbToHsv(red, green, blue);
            // 近白、近黑和灰色像素的色相不稳定，设饱和度/明度门限可减少噪声。
            if (hsv.saturation >= 0.12 && hsv.value >= 0.08) {
                int hueBin = int(hsv.hue / 15.0);
                if (hueBin > 23) {
                    hueBin = 23;
                }
                features.hueHistogram[hueBin] += 1;
                saturationSum += hsv.saturation;
                ++coloredPixelCount;
            }
            ++pixelCount;
        }
    }

    // 合格图片至少有一个像素；判断一次既避免除零，也保留可读的比例公式。
    if (pixelCount > 0) {
        features.brightness = brightnessSum / pixelCount;
        qint64 shadowCount = 0;
        qint64 midCount = 0;
        qint64 highCount = 0;
        // 0～4 为暗部，5～10 为中间调，11～15 为高光。这里保存比例而
        // 不只是平均值，是为了区分类似均值但明暗分布完全不同的照片。
        for (int index = 0; index < features.lumaHistogram.size(); ++index) {
            if (index < 5) {
                shadowCount += features.lumaHistogram.at(index);
            } else if (index < 11) {
                midCount += features.lumaHistogram.at(index);
            } else {
                highCount += features.lumaHistogram.at(index);
            }
        }
        features.shadowRatio = double(shadowCount) / pixelCount;
        features.midRatio = double(midCount) / pixelCount;
        features.highRatio = double(highCount) / pixelCount;
    }

    // 取出现次数最多的色相桶作为主色调；同值时保留较前桶，保证结果稳定。
    int maximumHueCount = 0;
    int dominantBin = -1;
    for (int index = 0; index < features.hueHistogram.size(); ++index) {
        if (features.hueHistogram.at(index) > maximumHueCount) {
            maximumHueCount = features.hueHistogram.at(index);
            dominantBin = index;
        }
    }

    // 全图为黑白或低饱和时不会统计到彩色像素，此时色相保持 -1 而非错误地归为红色。
    if (coloredPixelCount > 0) {
        features.averageSaturation = saturationSum / coloredPixelCount;
        if (dominantBin >= 0) {
            features.dominantHue = dominantBin * 15 + 7;
        }
    } else {
        features.dominantHue = -1;
    }

    photo.setFeatures(features);
    return photo;
}
