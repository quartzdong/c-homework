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

    if (delta <= 0.000001) {
        return result;
    }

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
        errorMessage->clear();
    }
    Photo photo(filePath);
    QImageReader reader(filePath);
    reader.setAutoTransform(true);
    const QImage source = reader.read();
    if (source.isNull()) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("无法读取图片：%1").arg(reader.errorString());
        }
        return photo;
    }

    const QFileInfo fileInfo(filePath);
    QDateTime capturedAt = fileInfo.lastModified();
    if (!capturedAt.isValid()) {
        capturedAt = QDateTime::currentDateTime();
    }
    photo.setFileInfo(fileInfo.size(), source.size(), capturedAt);

    QImage image = source;
    if (image.width() > 320 || image.height() > 320) {
        image = image.scaled(320, 320, Qt::KeepAspectRatio,
                             Qt::SmoothTransformation);
    }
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
            const int luminance = qBound(
                0, qRound(0.2126 * red + 0.7152 * green + 0.0722 * blue), 255);

            brightnessSum += luminance;
            int luminanceBin = luminance * 16 / 256;
            if (luminanceBin > 15) {
                luminanceBin = 15;
            }
            features.lumaHistogram[luminanceBin] += 1;

            const Hsv hsv = rgbToHsv(red, green, blue);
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

    if (pixelCount > 0) {
        features.brightness = brightnessSum / pixelCount;
        qint64 shadowCount = 0;
        qint64 midCount = 0;
        qint64 highCount = 0;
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

    int maximumHueCount = 0;
    int dominantBin = -1;
    for (int index = 0; index < features.hueHistogram.size(); ++index) {
        if (features.hueHistogram.at(index) > maximumHueCount) {
            maximumHueCount = features.hueHistogram.at(index);
            dominantBin = index;
        }
    }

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
