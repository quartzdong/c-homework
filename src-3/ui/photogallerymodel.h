/**
 * @file photogallerymodel.h
 * @brief 缩略图网格使用的 Qt 模型。
 */

#ifndef PHOTOGALLERYMODEL_H
#define PHOTOGALLERYMODEL_H

#include "domain/photo.h"

#include <QAbstractListModel>
#include <QHash>
#include <QIcon>

/**
 * @brief 将 QList<Photo> 暴露给 QListView 的自定义模型。
 *
 * 与每个缩略图创建一个 QListWidgetItem 不同，模型只保存业务对象并延迟
 * 读取缩略图；筛选或排序后只需重建一次模型数据。
 */
class PhotoGalleryModel : public QAbstractListModel
{
public:
    // 自定义角色让代理不必解析显示文本就能取得照片 ID 和原路径。
    enum Role {
        PhotoIdRole = Qt::UserRole + 1,
        PathRole,
        AvailableRole
    };

    explicit PhotoGalleryModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    // 根据滑块要求的宽度计算缩略图与网格尺寸，保证极值和宽高比始终合法。
    static QSize iconSizeForWidth(int width);
    static QSize gridSizeForWidth(int width);

    void setPhotos(const QList<Photo> &photos);
    Photo photoAt(int row) const;
    int rowForId(const QString &photoId) const;

private:
    // QIcon 缓存按全局 Photo ID 保存，同一照片在不同库中不会重复解码。
    QIcon thumbnailFor(const Photo &photo) const;

    QList<Photo> m_photos;
    mutable QHash<QString, QIcon> m_thumbnailCache;
};

#endif
