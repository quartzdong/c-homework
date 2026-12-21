#include "ui/mainwindow.h"

#include <QApplication>
#include <QCoreApplication>
#include <QFont>

int main(int argc, char *argv[])
{
    QCoreApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QApplication application(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("PhotoAtlas"));
    QCoreApplication::setApplicationName(QStringLiteral("PhotoAtlas"));
    QCoreApplication::setApplicationVersion(QStringLiteral("1.0.0"));

    QFont applicationFont(QStringLiteral("Microsoft YaHei UI"));
    applicationFont.setPointSize(9);
    application.setFont(applicationFont);

    MainWindow window;
    window.show();
    return application.exec();
}
