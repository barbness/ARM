#include "mainwindow.h"
#include "databasemanager.h"


#include <QApplication>
#include <QMessageBox>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);

    QString databaseError;

    if (!databasemanager::initDatabase(databaseError)){
        QMessageBox::critical(nullptr, "Ошибка базы данных", databaseError);
        return -1;
    }

    MainWindow w;
    w.show();
    return QCoreApplication::exec();
}
