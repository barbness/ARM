#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QStackedWidget>

// Forward declarations вместо включения заголовков
class Homework;
class Profiles;
class Schedule;

QT_BEGIN_NAMESPACE
namespace Ui {
    class MainWindow;
}
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow();

private slots:
    void showProfilePage();
    void showSchedulePage();
    void showHomeworkPage();

private:
    Ui::MainWindow* ui;

    QStackedWidget* stack;

    void setupPages();
    void connectNavigationButtons(QWidget* page);

    Homework* hw;
    Profiles* pr;
    Schedule* sch;
};

#endif // MAINWINDOW_H