/**
 * @file photorepository.cpp
 * @brief 画册数据的 JSON 序列化、加载与原子保存。
 *
 * 文件采用两个顶层数组：
 * - photos 保存唯一资产及其分析特征；
 * - libraries 保存库信息，并通过 memberships 中的 photoId 引用资产。
 *
 * 这正是“同一张照片可属于多个库，但不复制原图”的持久化表达。
 */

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
    // QVector 没有直接进入 QJsonArray 的构造方式，统一集中转换以便复用。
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
    // 哈希不是连续数值，用十六进制字符串保存，避免 JSON 双精度整数丢位。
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
    // 空路径表示使用生产环境位置；测试传入临时文件即可避免碰真实画册。
}

QString PhotoRepository::filePath() const
{
    return m_filePath;
}

bool PhotoRepository::save(const PhotoCatalog &catalog, QString *errorMessage)
{
    if (errorMessage) {
        // errorMessage 可选，允许调用方只关心成功与否而不创建文本变量。
        errorMessage->clear();
    }

    // 先序列化不重复的全局照片池。照片可能出现在多个库里，因此不能
    // 每个库都写入一份相同资产。
    QJsonArray photos;
    const QStringList libraryIds = catalog.libraryIds();
    for (const QString &libraryId : libraryIds) {
        const QList<Photo> libraryPhotos = catalog.photosForLibrary(libraryId);
        for (const Photo &photo : libraryPhotos) {
            // 同一资产可能被先遍历到的库加入，继续用 ID 检查并只写一次。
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

    // 库记录不重复保存图片特征，只保留 photoId 引用和成员关系。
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
    // format 和 version 是兼容性边界。读取时先检查 format，再解析业务字段。
    root.insert(QStringLiteral("format"), QStringLiteral("photo-atlas-catalog"));
    root.insert(QStringLiteral("version"), 1);
    root.insert(QStringLiteral("photos"), photos);
    root.insert(QStringLiteral("libraries"), libraries);

    // 首次启动时 data 目录可能不存在，写文件前先递归创建父目录。
    const QFileInfo fileInfo(m_filePath);
    if (!QDir().mkpath(fileInfo.absolutePath())) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("无法创建数据目录：%1").arg(fileInfo.absolutePath());
        }
        return false;
    }

    // QSaveFile 写临时文件并在 commit() 时替换正式文件，避免写到一半崩溃
    // 造成原画册数据同时丢失。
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
        // 首次启动没有文件是正常状态，应得到空画册而不是错误对话框。
        catalog.clear();
        return true;
    }

    // 使用普通 QFile 读取；文件不存在、无权限和 JSON 语法错误分别给出明确原因。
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
    // 有效画册必须是一个 JSON 对象，顶层数组或损坏文本都视为格式错误。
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

    // 使用临时 catalog 完整解析，全部成功后再替换调用方对象。
    // 这样中途发现坏记录时，界面不会停在“只加载了一半”的状态。
    PhotoCatalog loaded;
    const QJsonArray photos = root.value(QStringLiteral("photos")).toArray();
    for (const QJsonValue &value : photos) {
        if (!value.isObject()) {
            continue;
        }
        // 先加载照片池，后面读取库成员关系时才有对应的 photoId。
        const Photo photo = photoFromJson(value.toObject());
        if (!loaded.insertPhoto(photo)) {
            // 重复 ID 会让库引用指向两个资产，必须让加载整体失败而不是静默覆盖。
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
            // JSON 中库只引用 photoId；Photo 对象已经在上面的照片池阶段载入。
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
    // 初版使用 Qt 标准应用数据目录，数据随当前 Windows 用户保存。
    // 发布版和开发版默认应保持同一 applicationName，才能读到同一画册。
    QString directory =
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (directory.isEmpty()) {
        directory = QDir(QCoreApplication::applicationDirPath())
                        .filePath(QStringLiteral("data"));
    }
    return QDir(directory).filePath(QStringLiteral("catalog.json"));
}
