/**
 * @file photocatalog.h
 * @brief 全局照片池和照片库集合的声明。
 */

#ifndef PHOTOCATALOG_H
#define PHOTOCATALOG_H

#include "photo.h"
#include "photolibrary.h"

#include <QHash>
#include <QList>
#include <QStringList>

/**
 * @brief 统一维护照片资产、照片库和跨库引用关系。
 *
 * 该类的职责可以概括为三层：
 * 1. m_photos 保存每个文件对应的唯一 Photo；
 * 2. m_libraries 保存用户创建的库；
 * 3. PhotoLibrary 内部保存库到照片的成员关系。
 *
 * 这样界面无需了解引用计数，也不会因为从第一个库移除照片而误删资产。
 */
class PhotoCatalog
{
public:
    PhotoCatalog();

    QString createLibrary(const QString &name);
    bool insertLibrary(const PhotoLibrary &library);
    bool removeLibrary(const QString &libraryId);
    bool renameLibrary(const QString &libraryId, const QString &newName);

    int photoCount() const;
    int libraryCount() const;
    QStringList libraryIds() const;
    QStringList libraryNames() const;
    QString libraryIdByName(const QString &name) const;
    QString libraryName(const QString &libraryId) const;
    int libraryPhotoCount(const QString &libraryId) const;

    // addPhoto 会先按规范化路径查找已有资产；找到时只增加库成员关系。
    QString addPhoto(const Photo &photo, const QString &libraryId);
    bool insertPhoto(const Photo &photo);
    bool addPhotoToLibrary(const QString &libraryId, const QString &photoId);
    bool removePhotoFromLibrary(const QString &libraryId, const QString &photoId);
    bool libraryContains(const QString &libraryId, const QString &photoId) const;

    Photo photoById(const QString &photoId) const;
    QList<Photo> photosForLibrary(const QString &libraryId) const;
    QStringList photoIdsForLibrary(const QString &libraryId) const;
    QStringList librariesContaining(const QString &photoId) const;

    void clear();

private:
    PhotoLibrary *findLibrary(const QString &libraryId);
    const PhotoLibrary *findLibrary(const QString &libraryId) const;

    QHash<QString, Photo> m_photos;
    QList<PhotoLibrary> m_libraries;
};

#endif
