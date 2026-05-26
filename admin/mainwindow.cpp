#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "homework.h"
#include "profiles.h"
#include "schedule.h"

#include <QStackedWidget>
#include <QVBoxLayout>
#include <QLabel>
#include <QWidget>
#include <QPushButton>
#include <QDebug>


MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , stack(nullptr)
    , hw(nullptr)
    , pr(nullptr)
    , sch(nullptr)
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
    // Убедитесь, что layout существует
    QLayout* centralLayout = ui->centralwidget->layout();
    if (!centralLayout) {
        qDebug() << "Creating new layout for centralwidget";
        centralLayout = new QVBoxLayout(ui->centralwidget);
    }
    centralLayout->setContentsMargins(0, 0, 0, 0);

    stack = new QStackedWidget(ui->centralwidget);
    centralLayout->addWidget(stack);

    // Создаём виджеты
    hw = new Homework(this);
    pr = new Profiles(this);
    sch = new Schedule(this);

    // qDebug() << "Widgets created: hw=" << hw << "pr=" << pr << "sch=" << sch;

    // Добавляем в стек
    stack->addWidget(hw);
    stack->addWidget(pr);
    stack->addWidget(sch);

    // qDebug() << "Stack count:" << stack->count();
    // qDebug() << "Current widget:" << stack->currentWidget();

    stack->setCurrentWidget(hw);
    // qDebug() << "After setCurrentWidget:" << stack->currentWidget();

    // Проверяем видимость
    // qDebug() << "hw isVisible:" << hw->isVisible();
    // qDebug() << "stack isVisible:" << stack->isVisible();

    connectNavigationButtons(hw);
    connectNavigationButtons(pr);
    connectNavigationButtons(sch);
}

void MainWindow::showProfilePage()
{
    stack->setCurrentWidget(pr);
}

void MainWindow::showSchedulePage()
{
    stack->setCurrentWidget(sch);
}

void MainWindow::showHomeworkPage()
{
    stack->setCurrentWidget(hw);
}


void MainWindow::connectNavigationButtons(QWidget* page)
{
    if (auto btnProfile = page->findChild<QPushButton*>("btnProfile")) {
        connect(btnProfile, &QPushButton::clicked,
            this, &MainWindow::showProfilePage);
    }

    if (auto btnHomework = page->findChild<QPushButton*>("btnHomework")) {
        connect(btnHomework, &QPushButton::clicked,
            this, &MainWindow::showHomeworkPage);
    }


    if (auto btnHomework = page->findChild<QPushButton*>("btnSchedule")) {
        connect(btnHomework, &QPushButton::clicked,
            this, &MainWindow::showSchedulePage);
    }
}