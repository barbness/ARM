#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include "auth.h"
#include "userform.h"
#include "mainscreen.h"
#include "profilescreen.h"
#include "userhomework.h"
#include "schedule.h"

#include <QMainWindow>
#include <QWidget>
#include <QString>

class QTabWidget;
class QLineEdit;
class QPushButton;
class QStackedWidget;


QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class QStackedWidget;
class QWidget;
class QPushButton;

class Auth;
class userForm;


class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

private slots:
    void showMainPage(const QString& username);
    void showMainScreen();
    void showProfilePage();
    void showHomeworkPage();
    void showSchedulePage();
    void openUserForm(const QString& username);
    void goToAuthPage();

private:
    void setupPages();
    void connectNavigationButtons(QWidget *page);

private:
    Ui::MainWindow *ui;

    QStackedWidget *stack;

    Auth *authPage;
    userForm *userform;
    MainScreen *mainPage;
    ProfileScreen *profilePage;
    UserHomework *homeworkPage;
    Schedule *schedulePage;

    QString currentUsername; //понадобится позже для сервера или базы данных
    //ну ты понял кароч
};
#endif // MAINWINDOW_H
