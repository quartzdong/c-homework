#ifndef PHOTOCATALOG_H
#define PHOTOCATALOG_H

#include "photo.h"
#include "photolibrary.h"

#include <QHash>
#include <QList>
#include <QStringList>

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
