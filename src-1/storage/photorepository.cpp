#include "photorepository.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>

namespace {

QJsonArray integerVectorToJson(const QVector<int> &values)
{
    QJsonArray array;
    for (int value : values) {
        array.append(value);
    }
    return array;
}

QVector<int> jsonToIntegerVector(const QJsonValue &value)
{
    QVector<int> result;
    const QJsonArray array = value.toArray();
    for (const QJsonValue &item : array) {
        result.append(item.toInt());
    }
    return result;
}

QJsonObject photoToJson(const Photo &photo)
{
    const PhotoFeatures features = photo.features();
    QJsonObject featureObject;
    featureObject.insert(QStringLiteral("brightness"), features.brightness);
    featureObject.insert(QStringLiteral("shadowRatio"), features.shadowRatio);
    featureObject.insert(QStringLiteral("midRatio"), features.midRatio);
    featureObject.insert(QStringLiteral("highRatio"), features.highRatio);
    featureObject.insert(QStringLiteral("dominantHue"), features.dominantHue);
    featureObject.insert(QStringLiteral("averageSaturation"), features.averageSaturation);
    featureObject.insert(QStringLiteral("perceptualHash"),
                         QString::number(features.perceptualHash, 16));
    featureObject.insert(QStringLiteral("hueHistogram"),
                         integerVectorToJson(features.hueHistogram));
    featureObject.insert(QStringLiteral("lumaHistogram"),
                         integerVectorToJson(features.lumaHistogram));
    featureObject.insert(QStringLiteral("dateSource"), features.dateSource);

    QJsonObject result;
    result.insert(QStringLiteral("id"), photo.id());
    result.insert(QStringLiteral("path"), photo.path());
    result.insert(QStringLiteral("fileSize"), double(photo.fileSize()));
    result.insert(QStringLiteral("width"), photo.dimensions().width());
    result.insert(QStringLiteral("height"), photo.dimensions().height());
    result.insert(QStringLiteral("capturedAt"),
                  photo.capturedAt().toString(Qt::ISODate));
    result.insert(QStringLiteral("features"), featureObject);
    return result;
}

Photo photoFromJson(const QJsonObject &object)
{
    Photo photo(object.value(QStringLiteral("id")).toString(),
                object.value(QStringLiteral("path")).toString());
    photo.setFileInfo(
        qint64(object.value(QStringLiteral("fileSize")).toDouble()),
        QSize(object.value(QStringLiteral("width")).toInt(),
              object.value(QStringLiteral("height")).toInt()),
        QDateTime::fromString(object.value(QStringLiteral("capturedAt")).toString(),
                              Qt::ISODate));

    const QJsonObject featureObject = object.value(QStringLiteral("features")).toObject();
    PhotoFeatures features;
    features.brightness = featureObject.value(QStringLiteral("brightness")).toDouble();
    features.shadowRatio = featureObject.value(QStringLiteral("shadowRatio")).toDouble();
    features.midRatio = featureObject.value(QStringLiteral("midRatio")).toDouble();
    features.highRatio = featureObject.value(QStringLiteral("highRatio")).toDouble();
    features.dominantHue = featureObject.value(QStringLiteral("dominantHue")).toInt(-1);
    features.averageSaturation =
        featureObject.value(QStringLiteral("averageSaturation")).toDouble();
    features.perceptualHash =
        featureObject.value(QStringLiteral("perceptualHash")).toString()
            .toULongLong(nullptr, 16);
    features.hueHistogram =
        jsonToIntegerVector(featureObject.value(QStringLiteral("hueHistogram")));
    features.lumaHistogram =
        jsonToIntegerVector(featureObject.value(QStringLiteral("lumaHistogram")));
    features.dateSource = featureObject.value(QStringLiteral("dateSource")).toString();
    photo.setFeatures(features);
    return photo;
}

} // namespace

PhotoRepository::PhotoRepository(const QString &filePath)
    : m_filePath(filePath.isEmpty() ? defaultFilePath() : filePath)
{
}

QString PhotoRepository::filePath() const
{
    return m_filePath;
}

bool PhotoRepository::save(const PhotoCatalog &catalog, QString *errorMessage)
{
    if (errorMessage) {
        errorMessage->clear();
    }

    QJsonArray photos;
    const QStringList libraryIds = catalog.libraryIds();
    for (const QString &libraryId : libraryIds) {
        const QList<Photo> libraryPhotos = catalog.photosForLibrary(libraryId);
        for (const Photo &photo : libraryPhotos) {
            bool alreadyStored = false;
            for (const QJsonValue &value : photos) {
                if (value.toObject().value(QStringLiteral("id")).toString() == photo.id()) {
                    alreadyStored = true;
                    break;
                }
            }
            if (!alreadyStored) {
                photos.append(photoToJson(photo));
            }
        }
    }

    QJsonArray libraries;
    for (const QString &libraryId : libraryIds) {
        QJsonObject libraryObject;
        libraryObject.insert(QStringLiteral("id"), libraryId);
        libraryObject.insert(QStringLiteral("name"), catalog.libraryName(libraryId));
        libraryObject.insert(QStringLiteral("createdAt"), QDateTime::currentDateTime().toString(Qt::ISODate));

        QJsonArray memberships;
        const QStringList photoIds = catalog.photoIdsForLibrary(libraryId);
        for (const QString &photoId : photoIds) {
            QJsonObject membership;
            membership.insert(QStringLiteral("photoId"), photoId);
            membership.insert(QStringLiteral("addedAt"), QDateTime::currentDateTime().toString(Qt::ISODate));
            memberships.append(membership);
        }
        libraryObject.insert(QStringLiteral("memberships"), memberships);
        libraries.append(libraryObject);
    }

    QJsonObject root;
    root.insert(QStringLiteral("format"), QStringLiteral("photo-atlas-catalog"));
    root.insert(QStringLiteral("version"), 1);
    root.insert(QStringLiteral("photos"), photos);
    root.insert(QStringLiteral("libraries"), libraries);

    const QFileInfo fileInfo(m_filePath);
    if (!QDir().mkpath(fileInfo.absolutePath())) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("无法创建数据目录：%1").arg(fileInfo.absolutePath());
        }
        return false;
    }

    QSaveFile file(m_filePath);
    if (!file.open(QIODevice::WriteOnly)) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("无法写入数据文件：%1").arg(file.errorString());
        }
        return false;
    }

    const QByteArray bytes = QJsonDocument(root).toJson(QJsonDocument::Indented);
    if (file.write(bytes) != bytes.size()) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("数据写入不完整：%1").arg(file.errorString());
        }
        file.cancelWriting();
        return false;
    }

    if (!file.commit()) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("无法保存数据文件：%1").arg(file.errorString());
        }
        return false;
    }
    return true;
}

bool PhotoRepository::load(PhotoCatalog &catalog, QString *errorMessage) const
{
    if (errorMessage) {
        errorMessage->clear();
    }
    if (!QFileInfo::exists(m_filePath)) {
        catalog.clear();
        return true;
    }

    QFile file(m_filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("无法打开数据文件：%1").arg(file.errorString());
        }
        return false;
    }

    QJsonParseError parseError;
    const QJsonDocument document =
        QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("数据文件格式错误：%1")
                                .arg(parseError.errorString());
        }
        return false;
    }

    const QJsonObject root = document.object();
    if (root.value(QStringLiteral("format")).toString()
        != QStringLiteral("photo-atlas-catalog")) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("这不是本程序的数据文件");
        }
        return false;
    }

    PhotoCatalog loaded;
    const QJsonArray photos = root.value(QStringLiteral("photos")).toArray();
    for (const QJsonValue &value : photos) {
        if (!value.isObject()) {
            continue;
        }
        const Photo photo = photoFromJson(value.toObject());
        if (!loaded.insertPhoto(photo)) {
            if (errorMessage) {
                *errorMessage = QStringLiteral("数据中存在重复或无效的照片编号");
            }
            return false;
        }
    }

    const QJsonArray libraries = root.value(QStringLiteral("libraries")).toArray();
    for (const QJsonValue &value : libraries) {
        if (!value.isObject()) {
            continue;
        }
        const QJsonObject object = value.toObject();
        PhotoLibrary library(
            object.value(QStringLiteral("id")).toString(),
            object.value(QStringLiteral("name")).toString(),
            QDateTime::fromString(object.value(QStringLiteral("createdAt")).toString(),
                                  Qt::ISODate));
        const QJsonArray memberships = object.value(QStringLiteral("memberships")).toArray();
        for (const QJsonValue &membershipValue : memberships) {
            const QJsonObject membership = membershipValue.toObject();
            library.addPhoto(
                membership.value(QStringLiteral("photoId")).toString(),
                QDateTime::fromString(
                    membership.value(QStringLiteral("addedAt")).toString(),
                    Qt::ISODate));
        }
        if (!loaded.insertLibrary(library)) {
            if (errorMessage) {
                *errorMessage = QStringLiteral("数据中存在重复的照片库编号");
            }
            return false;
        }
    }

    catalog = loaded;
    return true;
}

QString PhotoRepository::defaultFilePath()
{
    QString directory =
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (directory.isEmpty()) {
        directory = QDir(QCoreApplication::applicationDirPath())
                        .filePath(QStringLiteral("data"));
    }
    return QDir(directory).filePath(QStringLiteral("catalog.json"));
}
