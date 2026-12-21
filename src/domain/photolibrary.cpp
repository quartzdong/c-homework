#include "photolibrary.h"

#include <QUuid>

namespace {

QString newIdentifier()
{
    QString identifier = QUuid::createUuid().toString();
    identifier.remove(QLatin1Char('{'));
    identifier.remove(QLatin1Char('}'));
    return identifier;
}

} // namespace

PhotoLibrary::PhotoLibrary()
    : PhotoLibrary(QString(), QStringLiteral("未命名照片库"))
{
}

PhotoLibrary::PhotoLibrary(const QString &id, const QString &name, const QDateTime &createdAt)
    : m_id(id.isEmpty()
               ? newIdentifier()
               : id),
      m_name(name.trimmed().isEmpty() ? QStringLiteral("未命名照片库") : name.trimmed()),
      m_createdAt(createdAt.isValid() ? createdAt : QDateTime::currentDateTime())
{
}

QString PhotoLibrary::id() const
{
    return m_id;
}

QString PhotoLibrary::name() const
{
    return m_name;
}

QDateTime PhotoLibrary::createdAt() const
{
    return m_createdAt;
}

int PhotoLibrary::photoCount() const
{
    return m_memberships.size();
}

void PhotoLibrary::setName(const QString &name)
{
    const QString trimmed = name.trimmed();
    if (!trimmed.isEmpty()) {
        m_name = trimmed;
    }
}

bool PhotoLibrary::addPhoto(const QString &photoId, const QDateTime &addedAt)
{
    if (photoId.isEmpty()) {
        return false;
    }
    if (!m_memberships.contains(photoId)) {
        m_memberships.insert(photoId,
                             addedAt.isValid() ? addedAt : QDateTime::currentDateTime());
    }
    return true;
}

bool PhotoLibrary::removePhoto(const QString &photoId)
{
    return m_memberships.remove(photoId) > 0;
}

bool PhotoLibrary::containsPhoto(const QString &photoId) const
{
    return m_memberships.contains(photoId);
}

QStringList PhotoLibrary::photoIds() const
{
    return m_memberships.keys();
}

QMap<QString, QDateTime> PhotoLibrary::memberships() const
{
    return m_memberships;
}
