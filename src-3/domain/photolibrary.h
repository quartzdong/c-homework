/**
 * @file photolibrary.h
 * @brief 单个照片库及其成员关系的声明。
 */

#ifndef PHOTOLIBRARY_H
#define PHOTOLIBRARY_H

#include <QDateTime>
#include <QMap>
#include <QString>
#include <QStringList>

/**
 * @brief 用户创建的照片库。
 *
 * PhotoLibrary 只保存照片 ID，不拥有 Photo 对象。这是允许同一照片属于
 * 多个库的关键设计：移除库内记录时只删除成员关系，不会顺带删除资产。
 */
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
    // 使用 Map 可以避免重复加入同一照片，同时记录每张照片首次加入的时间。
    QMap<QString, QDateTime> m_memberships;
};

#endif
