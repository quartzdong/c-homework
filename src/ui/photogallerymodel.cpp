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
    return parent.isValid() ? 0 : m_photos.size();
}

QVariant PhotoGalleryModel::data(const QModelIndex &index, int role) const
{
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

void PhotoGalleryModel::setPhotos(const QList<Photo> &photos)
{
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

    QImageReader reader(photo.path());
    reader.setAutoTransform(true);
    const QSize sourceSize = reader.size();
    if (sourceSize.isValid() && !sourceSize.isEmpty()) {
        QSize targetSize = sourceSize;
        targetSize.scale(QSize(188, 122), Qt::KeepAspectRatio);
        reader.setScaledSize(targetSize);
    }

    QImage image = reader.read();
    QPixmap pixmap;
    if (!image.isNull()) {
        pixmap = QPixmap::fromImage(image);
    } else {
        pixmap = QPixmap(188, 122);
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
