#ifndef PHOTOREPOSITORY_H
#define PHOTOREPOSITORY_H

#include "domain/photocatalog.h"

#include <QString>

class PhotoRepository
{
public:
    explicit PhotoRepository(const QString &filePath = QString());

    QString filePath() const;
    bool save(const PhotoCatalog &catalog, QString *errorMessage = nullptr);
    bool load(PhotoCatalog &catalog, QString *errorMessage = nullptr) const;

    static QString defaultFilePath();

private:
    QString m_filePath;
};

#endif
