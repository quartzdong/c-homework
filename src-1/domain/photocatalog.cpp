#include "photocatalog.h"

#include <algorithm>

PhotoCatalog::PhotoCatalog()
{
}

QString PhotoCatalog::createLibrary(const QString &name)
{
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty() || !libraryIdByName(trimmed).isEmpty()) {
        return QString();
    }

    PhotoLibrary library(QString(), trimmed);
    m_libraries.append(library);
    return library.id();
}

bool PhotoCatalog::insertLibrary(const PhotoLibrary &library)
{
    if (library.id().isEmpty() || findLibrary(library.id())) {
        return false;
    }
    m_libraries.append(library);
    return true;
}

bool PhotoCatalog::removeLibrary(const QString &libraryId)
{
    for (int index = 0; index < m_libraries.size(); ++index) {
        if (m_libraries.at(index).id() == libraryId) {
            m_libraries.removeAt(index);
            return true;
        }
    }
    return false;
}

bool PhotoCatalog::renameLibrary(const QString &libraryId, const QString &newName)
{
    PhotoLibrary *library = findLibrary(libraryId);
    if (!library || newName.trimmed().isEmpty()) {
        return false;
    }

    const QString existingId = libraryIdByName(newName);
    if (!existingId.isEmpty() && existingId != libraryId) {
        return false;
    }

    library->setName(newName);
    return true;
}

int PhotoCatalog::photoCount() const
{
    return m_photos.size();
}

int PhotoCatalog::libraryCount() const
{
    return m_libraries.size();
}

QStringList PhotoCatalog::libraryIds() const
{
    QStringList ids;
    for (const PhotoLibrary &library : m_libraries) {
        ids.append(library.id());
    }
    return ids;
}

QStringList PhotoCatalog::libraryNames() const
{
    QStringList names;
    for (const PhotoLibrary &library : m_libraries) {
        names.append(library.name());
    }
    return names;
}

QString PhotoCatalog::libraryIdByName(const QString &name) const
{
    for (const PhotoLibrary &library : m_libraries) {
        if (library.name().compare(name.trimmed(), Qt::CaseInsensitive) == 0) {
            return library.id();
        }
    }
    return QString();
}

QString PhotoCatalog::libraryName(const QString &libraryId) const
{
    const PhotoLibrary *library = findLibrary(libraryId);
    return library ? library->name() : QString();
}

int PhotoCatalog::libraryPhotoCount(const QString &libraryId) const
{
    const PhotoLibrary *library = findLibrary(libraryId);
    return library ? library->photoCount() : 0;
}

QString PhotoCatalog::addPhoto(const Photo &photo, const QString &libraryId)
{
    PhotoLibrary *library = findLibrary(libraryId);
    if (!library || photo.path().isEmpty()) {
        return QString();
    }

    for (auto iterator = m_photos.begin(); iterator != m_photos.end(); ++iterator) {
        if (iterator.value().hasSamePathAs(photo.path())) {
            library->addPhoto(iterator.key());
            return iterator.key();
        }
    }

    Photo storedPhoto = photo;
    if (storedPhoto.id().isEmpty() || m_photos.contains(storedPhoto.id())) {
        storedPhoto = Photo(photo.path());
        storedPhoto.setFileInfo(photo.fileSize(), photo.dimensions(), photo.capturedAt());
        storedPhoto.setFeatures(photo.features());
    }
    m_photos.insert(storedPhoto.id(), storedPhoto);
    library->addPhoto(storedPhoto.id());
    return storedPhoto.id();
}

bool PhotoCatalog::insertPhoto(const Photo &photo)
{
    if (photo.id().isEmpty() || photo.path().isEmpty() || m_photos.contains(photo.id())) {
        return false;
    }
    m_photos.insert(photo.id(), photo);
    return true;
}

bool PhotoCatalog::addPhotoToLibrary(const QString &libraryId, const QString &photoId)
{
    PhotoLibrary *library = findLibrary(libraryId);
    if (!library || !m_photos.contains(photoId)) {
        return false;
    }
    return library->addPhoto(photoId);
}

bool PhotoCatalog::removePhotoFromLibrary(const QString &libraryId, const QString &photoId)
{
    PhotoLibrary *library = findLibrary(libraryId);
    return library && library->removePhoto(photoId);
}

bool PhotoCatalog::libraryContains(const QString &libraryId, const QString &photoId) const
{
    const PhotoLibrary *library = findLibrary(libraryId);
    return library && library->containsPhoto(photoId);
}

Photo PhotoCatalog::photoById(const QString &photoId) const
{
    return m_photos.value(photoId);
}

QList<Photo> PhotoCatalog::photosForLibrary(const QString &libraryId) const
{
    QList<Photo> result;
    const PhotoLibrary *library = findLibrary(libraryId);
    if (!library) {
        return result;
    }

    const QStringList ids = library->photoIds();
    for (const QString &photoId : ids) {
        if (m_photos.contains(photoId)) {
            result.append(m_photos.value(photoId));
        }
    }

    std::sort(result.begin(), result.end(), [](const Photo &first, const Photo &second) {
        return first.fileName().localeAwareCompare(second.fileName()) < 0;
    });
    return result;
}

QStringList PhotoCatalog::photoIdsForLibrary(const QString &libraryId) const
{
    const PhotoLibrary *library = findLibrary(libraryId);
    return library ? library->photoIds() : QStringList();
}

QStringList PhotoCatalog::librariesContaining(const QString &photoId) const
{
    QStringList result;
    for (const PhotoLibrary &library : m_libraries) {
        if (library.containsPhoto(photoId)) {
            result.append(library.name());
        }
    }
    return result;
}

void PhotoCatalog::clear()
{
    m_photos.clear();
    m_libraries.clear();
}

PhotoLibrary *PhotoCatalog::findLibrary(const QString &libraryId)
{
    for (PhotoLibrary &library : m_libraries) {
        if (library.id() == libraryId) {
            return &library;
        }
    }
    return nullptr;
}

const PhotoLibrary *PhotoCatalog::findLibrary(const QString &libraryId) const
{
    for (const PhotoLibrary &library : m_libraries) {
        if (library.id() == libraryId) {
            return &library;
        }
    }
    return nullptr;
}
