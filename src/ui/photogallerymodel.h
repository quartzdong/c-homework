#ifndef PHOTOGALLERYMODEL_H
#define PHOTOGALLERYMODEL_H

#include "domain/photo.h"

#include <QAbstractListModel>
#include <QHash>
#include <QIcon>

class PhotoGalleryModel : public QAbstractListModel
{
public:
    enum Role {
        PhotoIdRole = Qt::UserRole + 1,
        PathRole,
        AvailableRole
    };

    explicit PhotoGalleryModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    void setPhotos(const QList<Photo> &photos);
    Photo photoAt(int row) const;
    int rowForId(const QString &photoId) const;

private:
    QIcon thumbnailFor(const Photo &photo) const;

    QList<Photo> m_photos;
    mutable QHash<QString, QIcon> m_thumbnailCache;
};

#endif
