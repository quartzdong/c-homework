#ifndef PHOTOANALYZER_H
#define PHOTOANALYZER_H

#include "domain/photo.h"

class PhotoAnalyzer
{
public:
    static Photo analyze(const QString &filePath, QString *errorMessage = nullptr);
};

#endif
