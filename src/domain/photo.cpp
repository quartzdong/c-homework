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
    m_fileSize = qMax<qint64>(0, fileSize);
    m_dimensions = dimensions;
    m_capturedAt = capturedAt;
}

void Photo::setFeatures(const PhotoFeatures &features)
{
    m_features = features;
    m_features.shadowRatio = qBound(0.0, m_features.shadowRatio, 1.0);
    m_features.midRatio = qBound(0.0, m_features.midRatio, 1.0);
    m_features.highRatio = qBound(0.0, m_features.highRatio, 1.0);
    m_features.averageSaturation = qBound(0.0, m_features.averageSaturation, 1.0);
}

bool Photo::isFileAvailable() const
{
    return QFileInfo(m_path).isFile();
}

bool Photo::hasSamePathAs(const QString &otherPath) const
{
    return pathsEqual(m_path, otherPath);
}

QString Photo::normalizedPath(const QString &path)
{
    const QFileInfo fileInfo(path);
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
    return normalizedFirst.compare(normalizedSecond, Qt::CaseInsensitive) == 0;
#else
    return normalizedFirst == normalizedSecond;
#endif
}
