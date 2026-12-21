/**
 * @file photo.cpp
 * @brief Photo 实体的构造、路径规范化和边界保护。
 */

#include "photo.h"

#include <QDir>
#include <QFileInfo>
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

Photo::Photo()
    : m_id(),
      m_path(),
      m_fileSize(0),
      m_dimensions(),
      m_capturedAt(),
      m_features()
{
}

Photo::Photo(const QString &path)
    : Photo(QString(), path)
{
}

Photo::Photo(const QString &id, const QString &path)
    : m_id(id.isEmpty()
               ? newIdentifier()
               : id),
      m_path(normalizedPath(path)),
      m_fileSize(0),
      m_dimensions(),
      m_capturedAt(),
      m_features()
{
    // ID 由调用方提供时表示从 JSON 恢复；为空时用于首次导入。
    // 路径在构造阶段就规范化，后续资产判重和持久化都使用同一形式。
}

QString Photo::id() const
{
    return m_id;
}

QString Photo::path() const
{
    return m_path;
}

QString Photo::fileName() const
{
    return QFileInfo(m_path).fileName();
}

qint64 Photo::fileSize() const
{
    return m_fileSize;
}

QSize Photo::dimensions() const
{
    return m_dimensions;
}

QDateTime Photo::capturedAt() const
{
    return m_capturedAt;
}

PhotoFeatures Photo::features() const
{
    return m_features;
}

QString Photo::dateSource() const
{
    return m_features.dateSource;
}

void Photo::setFileInfo(qint64 fileSize, const QSize &dimensions, const QDateTime &capturedAt)
{
    // 文件系统读取失败时可能给出负数，统一压到合法范围，界面层不再重复判断。
    m_fileSize = qMax<qint64>(0, fileSize);
    m_dimensions = dimensions;
    m_capturedAt = capturedAt;
}

void Photo::setFeatures(const PhotoFeatures &features)
{
    m_features = features;

    // 分析阶段使用浮点计算，序列化或旧数据可能带有微小越界，这里作为最后防线。
    m_features.shadowRatio = qBound(0.0, m_features.shadowRatio, 1.0);
    m_features.midRatio = qBound(0.0, m_features.midRatio, 1.0);
    m_features.highRatio = qBound(0.0, m_features.highRatio, 1.0);
    m_features.averageSaturation = qBound(0.0, m_features.averageSaturation, 1.0);
}

bool Photo::isFileAvailable() const
{
    // 仅检查原文件是否仍存在，不自动删除缺失记录，用户可以在界面中看到并修复。
    return QFileInfo(m_path).isFile();
}

bool Photo::hasSamePathAs(const QString &otherPath) const
{
    return pathsEqual(m_path, otherPath);
}

QString Photo::normalizedPath(const QString &path)
{
    const QFileInfo fileInfo(path);

    // 文件存在时优先使用 canonicalFilePath，能够消除符号链接和冗余目录。
    // 文件暂时缺失时仍保留绝对路径，方便用户恢复原文件后继续引用。
    const QString canonicalPath = fileInfo.canonicalFilePath();
    if (!canonicalPath.isEmpty()) {
        return QDir::cleanPath(canonicalPath);
    }
    return QDir::cleanPath(fileInfo.absoluteFilePath());
}

bool Photo::pathsEqual(const QString &first, const QString &second)
{
    const QString normalizedFirst = normalizedPath(first);
    const QString normalizedSecond = normalizedPath(second);
#ifdef Q_OS_WIN
    // Windows 的文件名通常不区分大小写，否则同一路径可能被重复导入。
    return normalizedFirst.compare(normalizedSecond, Qt::CaseInsensitive) == 0;
#else
    return normalizedFirst == normalizedSecond;
#endif
}
