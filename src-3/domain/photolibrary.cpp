/**
 * @file photolibrary.cpp
 * @brief PhotoLibrary 的成员管理实现。
 */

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
    // 名称去除首尾空格，避免用户误输入“旅行 ”和“旅行”形成视觉上相同的库。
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
    // setter 自身也拒绝空名称；界面校验只能改善体验，不能替代业务层约束。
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
        // 重复加入时保留第一次加入时间，避免只切换库就把历史时间刷新掉。
        m_memberships.insert(photoId,
                             addedAt.isValid() ? addedAt : QDateTime::currentDateTime());
    }
    return true;
}

bool PhotoLibrary::removePhoto(const QString &photoId)
{
    // 只移除 ID 与库之间的关系；PhotoCatalog 中的资产仍可能被其他库引用。
    return m_memberships.remove(photoId) > 0;
}

bool PhotoLibrary::containsPhoto(const QString &photoId) const
{
    // 只检查当前库的成员关系，不能据此推断全局照片池中是否存在该资产。
    return m_memberships.contains(photoId);
}

QStringList PhotoLibrary::photoIds() const
{
    // QMap::keys 返回阶段性的 ID 快照；调用方排序时不会改动库内关系。
    return m_memberships.keys();
}

QMap<QString, QDateTime> PhotoLibrary::memberships() const
{
    // 返回副本，避免外部代码绕过 addPhoto/removePhoto 直接修改成员表。
    return m_memberships;
}
