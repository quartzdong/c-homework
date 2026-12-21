/**
 * @file photoanalyzer.h
 * @brief 本地图片特征分析接口。
 */

#ifndef PHOTOANALYZER_H
#define PHOTOANALYZER_H

#include "domain/photo.h"

/**
 * @brief 从图片像素直接计算亮度、影调分布、色调和差异哈希。
 *
 * 项目没有把分类工作交给现成的图片管理组件，而是自行读取 QImage 像素，
 * 通过公开的亮度权重、HSV 转换、阈值规则和哈希算法形成可测试的业务数据。
 */
class PhotoAnalyzer
{
public:
    // 分析失败时返回带原路径的 Photo，并通过 errorMessage 说明原因。
    static Photo analyze(const QString &filePath, QString *errorMessage = nullptr);
};

#endif
