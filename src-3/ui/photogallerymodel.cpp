/**
 * @file photogallerymodel.cpp
 * @brief 缩略图模型的数据角色与图片读取实现。
 */

#include "photogallerymodel.h"

#include <QFileInfo>
#include <QImage>
#include <QImageReader>
#include <QPainter>

PhotoGalleryModel::PhotoGalleryModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

int PhotoGalleryModel::rowCount(const QModelIndex &parent) const
{
    // 列表模型没有子层级；带 parent 的请求必须返回 0，否则 QListView 会错误递归。
    return parent.isValid() ? 0 : m_photos.size();
}

QVariant PhotoGalleryModel::data(const QModelIndex &index, int role) const
{
    // 排序、刷新瞬间可能暂时收到无效索引，统一返回空 QVariant 是最安全的约定。
    if (!index.isValid() || index.row() < 0 || index.row() >= m_photos.size()) {
        return QVariant();
    }

    const Photo &photo = m_photos.at(index.row());
    switch (role) {
    case Qt::DisplayRole:
        return photo.fileName();
    case Qt::DecorationRole:
        return thumbnailFor(photo);
    case Qt::ToolTipRole:
        return QStringLiteral("%1\n%2 × %3 · %4\n%5")
            .arg(photo.fileName())
            .arg(photo.dimensions().width())
            .arg(photo.dimensions().height())
            .arg(photo.capturedAt().toString(QStringLiteral("yyyy-MM-dd HH:mm")))
            .arg(photo.path());
    case Qt::TextAlignmentRole:
        return int(Qt::AlignHCenter | Qt::AlignVCenter);
    case PhotoIdRole:
        return photo.id();
    case PathRole:
        return photo.path();
    case AvailableRole:
        return photo.isFileAvailable();
    default:
        return QVariant();
    }
}

QHash<int, QByteArray> PhotoGalleryModel::roleNames() const
{
    QHash<int, QByteArray> names;
    names.insert(PhotoIdRole, "photoId");
    names.insert(PathRole, "path");
    names.insert(AvailableRole, "available");
    return names;
}

QSize PhotoGalleryModel::iconSizeForWidth(int width)
{
    // 缩略图卡片采用与原界面相同的 188:122 比例，允许范围是 100～280 像素。
    const int clampedWidth = qBound(100, width, 280);
    const int height = qRound(clampedWidth * 122.0 / 188.0);
    return QSize(clampedWidth, height);
}

QSize PhotoGalleryModel::gridSizeForWidth(int width)
{
    const QSize iconSize = iconSizeForWidth(width);
    // 26 像素留给卡片左右内边距，44 像素放在下方显示文件名。
    return QSize(iconSize.width() + 26, iconSize.height() + 44);
}

void PhotoGalleryModel::setPhotos(const QList<Photo> &photos)
{
    // begin/endResetModel 通知视图整批数据已替换。缩略图缓存不清空，
    // 因为重复出现的 Photo ID 对应同一个磁盘文件，可直接复用已解码图标。
    beginResetModel();
    m_photos = photos;
    endResetModel();
}

Photo PhotoGalleryModel::photoAt(int row) const
{
    if (row < 0 || row >= m_photos.size()) {
        return Photo();
    }
    return m_photos.at(row);
}

int PhotoGalleryModel::rowForId(const QString &photoId) const
{
    for (int index = 0; index < m_photos.size(); ++index) {
        if (m_photos.at(index).id() == photoId) {
            return index;
        }
    }
    return -1;
}

QIcon PhotoGalleryModel::thumbnailFor(const Photo &photo) const
{
    if (m_thumbnailCache.contains(photo.id())) {
        return m_thumbnailCache.value(photo.id());
    }

    // setAutoTransform 会应用 JPG 中的 EXIF 方向，避免竖拍照片在缩略图中横倒。
    QImageReader reader(photo.path());
    reader.setAutoTransform(true);
    const QSize sourceSize = reader.size();
    // 在解码阶段就指定目标尺寸，比先读取原图再缩放更节省内存。
    if (sourceSize.isValid() && !sourceSize.isEmpty()) {
        QSize targetSize = sourceSize;
        // 按最大滑块尺寸缓存，显示较小或较大缩略图时都能保持清晰。
        targetSize.scale(iconSizeForWidth(280), Qt::KeepAspectRatio);
        reader.setScaledSize(targetSize);
    }

    QImage image = reader.read();
    QPixmap pixmap;
    // 文件被移动、损坏或格式插件缺失时仍返回占位图，不让单个坏文件拖垮列表。
    if (!image.isNull()) {
        pixmap = QPixmap::fromImage(image);
    } else {
        pixmap = QPixmap(iconSizeForWidth(280));
        pixmap.fill(QColor(QStringLiteral("#303438")));
        QPainter painter(&pixmap);
        painter.setPen(QColor(QStringLiteral("#d27b6b")));
        painter.drawText(pixmap.rect(), Qt::AlignCenter,
                         QStringLiteral("图片不可用"));
        painter.end();
    }

    const QIcon icon(pixmap);
    m_thumbnailCache.insert(photo.id(), icon);
    return icon;
}
