#ifndef PHOTOLIBRARY_H
#define PHOTOLIBRARY_H

#include <QDateTime>
#include <QMap>
#include <QString>
#include <QStringList>

class PhotoLibrary
{
public:
    PhotoLibrary();
    PhotoLibrary(const QString &id,
                 const QString &name,
                 const QDateTime &createdAt = QDateTime::currentDateTime());

    QString id() const;
    QString name() const;
    QDateTime createdAt() const;
    int photoCount() const;

    void setName(const QString &name);
    bool addPhoto(const QString &photoId, const QDateTime &addedAt = QDateTime::currentDateTime());
    bool removePhoto(const QString &photoId);
    bool containsPhoto(const QString &photoId) const;
    QStringList photoIds() const;
    QMap<QString, QDateTime> memberships() const;

private:
    QString m_id;
    QString m_name;
    QDateTime m_createdAt;
    QMap<QString, QDateTime> m_memberships;
};

#endif
