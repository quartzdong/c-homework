/**
 * @file classification.h
 * @brief 照片分类策略及影调/色调标签规则。
 */

#ifndef CLASSIFICATION_H
#define CLASSIFICATION_H

#include "domain/photo.h"

#include <QList>
#include <QMap>
#include <QString>
#include <QStringList>

QString photoBrightnessCategory(const Photo &photo);
QString photoColorCategory(const Photo &photo);

/**
 * @brief 自动分类的统一接口。
 *
 * 窗口只依赖这个抽象类。以后增加新的分类维度时，只需实现 id、显示名称
 * 和 classify 三个约定，不必修改照片实体或保存格式。
 */
class ClassificationStrategy
{
public:
    virtual ~ClassificationStrategy() {}

    virtual QString id() const = 0;
    virtual QString displayName() const = 0;
    virtual QMap<QString, QStringList> classify(const QList<Photo> &photos) const = 0;
};

class BrightnessClassifier : public ClassificationStrategy
{
public:
    QString id() const override;
    QString displayName() const override;
    QMap<QString, QStringList> classify(const QList<Photo> &photos) const override;
};

class ColorToneClassifier : public ClassificationStrategy
{
public:
    QString id() const override;
    QString displayName() const override;
    QMap<QString, QStringList> classify(const QList<Photo> &photos) const override;
};

class DateClassifier : public ClassificationStrategy
{
public:
    QString id() const override;
    QString displayName() const override;
    QMap<QString, QStringList> classify(const QList<Photo> &photos) const override;
};

class SimilarityClassifier : public ClassificationStrategy
{
public:
    QString id() const override;
    QString displayName() const override;
    QMap<QString, QStringList> classify(const QList<Photo> &photos) const override;
};

#endif
