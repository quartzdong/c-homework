#ifndef CLASSIFICATION_H
#define CLASSIFICATION_H

#include "domain/photo.h"

#include <QList>
#include <QMap>
#include <QString>
#include <QStringList>

QString photoBrightnessCategory(const Photo &photo);
QString photoColorCategory(const Photo &photo);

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
