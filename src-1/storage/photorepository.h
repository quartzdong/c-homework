/**
 * @file photorepository.h
 * @brief 照片画册 JSON 持久化接口。
 */

#ifndef PHOTOREPOSITORY_H
#define PHOTOREPOSITORY_H

#include "domain/photocatalog.h"

#include <QString>

/**
 * @brief 负责 PhotoCatalog 与本地 JSON 文件之间的转换。
 *
 * 构造函数允许测试传入临时文件，生产环境则使用 defaultFilePath()。
 * 业务对象不直接拼写 JSON，避免保存格式的变化扩散到整个项目。
 */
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
