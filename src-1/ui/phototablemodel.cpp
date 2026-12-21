/**
 * @file phototablemodel.cpp
 * @brief 照片属性表格的单元格显示逻辑。
 */

#include "phototablemodel.h"

#include "analysis/classification.h"

namespace {

QString formattedSize(qint64 bytes)
{
    // 表格使用紧凑的单位显示；保留两位小数足以区分本地照片大小。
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
    // 模型只负责展示，列号到 Photo 字段的映射集中在这里，不向界面泄露内部结构。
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
            // 亮度内部以 0～255 保存，表格不显示分析用的小数噪声。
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

    // 数值和日期居中，名称与路径左对齐，便于快速纵向比较。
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
    // 竖向表头被隐藏，仅对横向表头的显示角色返回中文列名。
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
    // 与缩略图模型使用同一批 Photo 快照，保证视图切换时行数和照片顺序一致。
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
