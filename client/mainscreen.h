#ifndef MAINSCREEN_H
#define MAINSCREEN_H

#pragma once

#include <QWidget>
#include <QVBoxLayout>
#include <QString>
#include <QLayout>

namespace Ui {
class MainScreen;
}

class MainScreen : public QWidget
{
    Q_OBJECT

public:
    explicit MainScreen(QWidget *parent = nullptr);

    // Дополнительный конструктор: можно сразу передать логин пользователя.
    // Так MainScreen сразу сможет загрузить ближайшее занятие с сервера.
    explicit MainScreen(const QString &login, QWidget *parent = nullptr);

    ~MainScreen();

    // Логин нужен для серверных запросов:
    // по нему ищем ближайшее занятие в расписании и прогресс по домашнему заданию.
    void setCurrentLogin(const QString &login);

    // Можно использовать для проверки, какой логин сейчас установлен.
    QString getCurrentLogin() const;

    // Полностью обновляет главный экран данными с сервера.
    void loadProgress();

private:
    Ui::MainScreen *ui;

    QVBoxLayout *tasksLayout = nullptr;

    // Здесь хранится логин текущего пользователя.
    // Без него MainScreen не сможет понять, чьё расписание искать на сервере.
    QString currentLogin;

    void setupScreen();
    void clearLayout(QLayout *layout);

    // Общая функция для красивого вывода ошибок/пустых состояний в блоке прогресса.
    void showMessageCard(const QString &text, bool isError = false);
};

#endif // MAINSCREEN_H
