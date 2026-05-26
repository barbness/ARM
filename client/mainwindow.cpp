#include "mainwindow.h"
#include "./ui_mainwindow.h"

#include "auth.h"
#include "userform.h"
#include "databasemanager.h"
#include "mainscreen.h"
#include "profilescreen.h"
#include "userhomework.h"
#include "schedule.h"

#include <QStackedWidget>
#include <QVBoxLayout>
#include <QLabel>
#include <QWidget>
#include <QPushButton>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , stack(nullptr)
    , authPage(nullptr)
    , userform(nullptr)
    , mainPage(nullptr)
    , homeworkPage(nullptr)
    , schedulePage(nullptr)
{
    ui->setupUi(this);
    setupPages();
}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::setupPages()
{
    QVBoxLayout *centralLayout = new QVBoxLayout(ui->centralwidget);
    centralLayout->setContentsMargins(0, 0, 0, 0);

    stack = new QStackedWidget(ui->centralwidget);
    centralLayout->addWidget(stack);

    //авторизация
    authPage = new Auth(this);
    //анкета пользователя
    userform = new userForm(this);
    // страница входа
    mainPage = new MainScreen(this);
    // страница профиля
    profilePage = new ProfileScreen(this);
    //страница в дз
    homeworkPage = new UserHomework(this);
    //страница с расписанием
    schedulePage = new Schedule(this);

    //добавление страниц в стек
    stack->addWidget(authPage);
    stack->addWidget(userform);
    stack->addWidget(mainPage);
    stack->addWidget(profilePage);
    stack->addWidget(homeworkPage);
    stack->addWidget(schedulePage);

    stack->setCurrentWidget(authPage);

    //подключаем все коннекты
    connect(authPage, &Auth::registrationSuccess,
            this, &MainWindow::openUserForm);
    connect(authPage, &Auth::loginSuccess,
            this, &MainWindow::showMainPage);
    connect(userform, &userForm::formCompleted, this, [this]() {
        stack->setCurrentWidget(mainPage);
    });

    connectNavigationButtons(mainPage);
    connectNavigationButtons(profilePage);
    connectNavigationButtons(homeworkPage);
    connectNavigationButtons(schedulePage);
}


void MainWindow::showMainPage(const QString& username)
{
    currentUsername = username.trimmed();

    if (mainPage) {mainPage->setCurrentLogin(currentUsername);}

    if (profilePage) {profilePage->setCurrentLogin(currentUsername);}

    if (schedulePage) {schedulePage->setCurrentLogin(currentUsername);}

    if (homeworkPage) {homeworkPage->setCurrentLogin(currentUsername);}

    stack->setCurrentWidget(mainPage);
}

void MainWindow::showMainScreen()
{
    if (!mainPage) {
        return;
    }
    mainPage->setCurrentLogin(currentUsername);

    stack->setCurrentWidget(mainPage);
}

void MainWindow::showProfilePage()
{
    if (profilePage) {
        profilePage->setCurrentLogin(currentUsername);
        stack->setCurrentWidget(profilePage);
    }
}

void MainWindow::showSchedulePage()
{
    if (schedulePage) {
        schedulePage->setCurrentLogin(currentUsername);
        stack->setCurrentWidget(schedulePage);
    }
}

void MainWindow::showHomeworkPage()
{
    if (homeworkPage) {
        homeworkPage->setCurrentLogin(currentUsername);
        stack->setCurrentWidget(homeworkPage);
    }
}

void MainWindow::openUserForm(const QString& username)
{
    currentUsername = username;
    userform->setCurrentLogin(username);
    stack->setCurrentWidget(userform);
}

void MainWindow::goToAuthPage(){
    stack->setCurrentWidget(authPage);
}

void MainWindow::connectNavigationButtons(QWidget *page)
{
    if (!page) {
        return;
    }

    if (QPushButton *btn = page->findChild<QPushButton*>("btnMainScreen")) {
        connect(btn, &QPushButton::clicked,
                this, &MainWindow::showMainScreen,
                Qt::UniqueConnection);
    }

    if (QPushButton *btn = page->findChild<QPushButton*>("btnProfile")) {
        connect(btn, &QPushButton::clicked,
                this, &MainWindow::showProfilePage,
                Qt::UniqueConnection);
    }

    if (QPushButton *btn = page->findChild<QPushButton*>("btnHomework")) {
        connect(btn, &QPushButton::clicked,
                this, &MainWindow::showHomeworkPage,
                Qt::UniqueConnection);
    }

    if (QPushButton *btn = page->findChild<QPushButton*>("btnSchedule")) {
        connect(btn, &QPushButton::clicked,
                this, &MainWindow::showSchedulePage,
                Qt::UniqueConnection);
    }
}