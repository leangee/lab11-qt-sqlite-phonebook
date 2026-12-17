#include "mainwindow.h"
#include <QApplication>
#include <QCoreApplication>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("QtLabs"));
    QCoreApplication::setApplicationName(QStringLiteral("PhoneBook"));
    MainWindow window;
    window.show();
    return app.exec();
}
