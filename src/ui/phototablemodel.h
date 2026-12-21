#ifndef PHOTOTABLEMODEL_H
#define PHOTOTABLEMODEL_H

#include "domain/photo.h"

#include <QAbstractTableModel>

class PhotoTableModel : public QAbstractTableModel
{
public:
    enum Column {
        NameColumn,
        SizeColumn,
        DateColumn,
        BrightnessColumn,
        ToneColumn,
        ColorColumn,
        PathColumn,
        ColumnCount
    };

    explicit PhotoTableModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation,
                        int role = Qt::DisplayRole) const override;

    void setPhotos(const QList<Photo> &photos);
    Photo photoAt(int row) const;
    int rowForId(const QString &photoId) const;

private:
    QList<Photo> m_photos;
};

#endif
