/**
 * @file phototablemodel.h
 * @brief “属性表格”视图使用的只读表格模型。
 */

#ifndef PHOTOTABLEMODEL_H
#define PHOTOTABLEMODEL_H

#include "domain/photo.h"

#include <QAbstractTableModel>

/**
 * @brief 以固定列展示照片文件信息与分析结果。
 *
 * 此模型只提供读取接口。表格视图禁用编辑后，所有业务修改仍应经过
 * PhotoCatalog，而不是让用户直接改模型中的临时副本。
 */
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
