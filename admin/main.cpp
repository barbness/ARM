#include "mainwindow.h"
// #include "Schedule.h"

#include <QApplication>

#include "Network.h"
#include "databasemanager.h"
#include <qDebug>

int main(int argc, char *argv[]) {
    QApplication a(argc, argv);

    if (getIsServerStart(500)) { qDebug() << "____server already running____"; }
    else { qDebug() << "____server is not running____"; startServer(500); }
    qDebug();

    QString er;
    databasemanager::initDatabase(er);

    MainWindow w;
    w.show();

    return a.exec();
}

