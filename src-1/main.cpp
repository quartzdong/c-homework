/**
 * @file main.cpp
 * @brief 光影画册（初版）程序入口。
 *
 * 这里只负责建立 Qt 应用上下文、设置应用标识和加载主窗口。照片分析、
 * 分类与保存逻辑均放在业务类中，避免把程序初始化过程写成业务逻辑。
 */

#include "ui/mainwindow.h"

#include <QApplication>
#include <QCoreApplication>
#include <QFont>

int main(int argc, char *argv[])
{
    // 在 QApplication 创建前打开高 DPI 支持，避免高分屏上的界面字体过小。
    QCoreApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QApplication application(argc, argv);

    // 固定的组织名和应用名也是运行数据目录的组成部分，修改前要同步考虑旧数据。
    QCoreApplication::setOrganizationName(QStringLiteral("PhotoAtlas"));
    QCoreApplication::setApplicationName(QStringLiteral("PhotoAtlas"));
    QCoreApplication::setApplicationVersion(QStringLiteral("1.0.0"));

    QFont applicationFont(QStringLiteral("Microsoft YaHei UI"));
    applicationFont.setPointSize(9);
    application.setFont(applicationFont);

    // MainWindow 自己管理数据加载、导入任务和关闭时的保存。
    MainWindow window;
    window.show();
    return application.exec();
}
