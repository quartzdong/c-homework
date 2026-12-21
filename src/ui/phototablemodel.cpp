#include "phototablemodel.h"

#include "analysis/classification.h"

namespace {

QString formattedSize(qint64 bytes)
{
    const double kilobytes = double(bytes) / 1024.0;
    if (kilobytes < 1024.0) {
        return QStringLiteral("%1 KB").arg(kilobytes, 0, 'f', 1);
    }
    return QStringLiteral("%1 MB").arg(kilobytes / 1024.0, 0, 'f', 2);
}

} // namespace

PhotoTableModel::PhotoTableModel(QObject *parent)
    : QAbstractTableModel(parent)
{
}

int PhotoTableModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_photos.size();
}

int PhotoTableModel::columnCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : ColumnCount;
}

QVariant PhotoTableModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_photos.size()) {
        return QVariant();
    }

    const Photo &photo = m_photos.at(index.row());
    if (role == Qt::DisplayRole) {
        switch (index.column()) {
        case NameColumn:
            return photo.fileName();
        case SizeColumn:
            return formattedSize(photo.fileSize());
        case DateColumn:
            return photo.capturedAt().toString(QStringLiteral("yyyy-MM-dd HH:mm"));
        case BrightnessColumn:
            return QStringLiteral("%1 / 255")
                .arg(photo.features().brightness, 0, 'f', 0);
        case ToneColumn:
            return photoBrightnessCategory(photo);
        case ColorColumn:
            return photoColorCategory(photo);
        case PathColumn:
            return photo.path();
        default:
            return QVariant();
        }
    }

    if (role == Qt::TextAlignmentRole
        && (index.column() == SizeColumn || index.column() == DateColumn
            || index.column() == BrightnessColumn)) {
        return int(Qt::AlignCenter);
    }
    if (role == Qt::ToolTipRole) {
        return photo.path();
    }
    if (role == Qt::UserRole) {
        return photo.id();
    }
    return QVariant();
}

QVariant PhotoTableModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole) {
        return QVariant();
    }

    switch (section) {
    case NameColumn:
        return QStringLiteral("文件名");
    case SizeColumn:
        return QStringLiteral("大小");
    case DateColumn:
        return QStringLiteral("拍摄日期");
    case BrightnessColumn:
        return QStringLiteral("亮度");
    case ToneColumn:
        return QStringLiteral("影调");
    case ColorColumn:
        return QStringLiteral("色调");
    case PathColumn:
        return QStringLiteral("文件地址");
    default:
        return QVariant();
    }
}

void PhotoTableModel::setPhotos(const QList<Photo> &photos)
{
    beginResetModel();
    m_photos = photos;
    endResetModel();
}

Photo PhotoTableModel::photoAt(int row) const
{
    if (row < 0 || row >= m_photos.size()) {
        return Photo();
    }
    return m_photos.at(row);
}

int PhotoTableModel::rowForId(const QString &photoId) const
{
    for (int index = 0; index < m_photos.size(); ++index) {
        if (m_photos.at(index).id() == photoId) {
            return index;
        }
    }
    return -1;
}
