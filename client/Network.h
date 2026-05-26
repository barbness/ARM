// Network.h
#ifndef NETWORK_H
#define NETWORK_H

#include <QDate>
#include <QJsonArray>
#include <QJsonObject>
#include <QList>
#include <QString>
#include <QVector>

#include "databasemanager.h"

QJsonObject serverAnswerParser(QString jsonString);
QJsonArray strToArrJsonVal(QString jsonString);

QString selectFromServerDB(QString tableName, QString select, QString filter);
QString insertIntoServerDB(QString tableName, QString insertparam, QString values);
QString deleteFromServerDB(QString tableName, QString filter);
QString updateFromServerDB(QString tableName, QString setParam, QString filter);

bool getIsServerStart(int wait);
bool startServer(int wait);

// Финальная регистрация пользователя на сервере.
// Вызывать только после того, как анкета полностью заполнена.
// passwordHash — уже готовый hash пароля из локальной таблицы users, не открытый пароль.
bool sendCompletedRegistrationToServer(
    const QString& login,
    const QString& passwordHash,
    const UserFormData& formData,
    QString& errorMessage
    );

QVector<ScheduleItem> loadScheduleFromServer(const QDate& date, QString& errorMessage);
QVector<QVector<ScheduleItem>> loadMonthScheduleFromServer(int month, int year, QString& errorMessage);
bool sendScheduleRequestToServer(const QString& login, const QDate& date, const QString& time, QString& errorMessage);

// Возвращает ближайшее будущее занятие пользователя из серверной таблицы schedule.
ScheduleItem loadNextLessonForUserFromServer(const QString& login, QString& errorMessage);

// Возвращает сгруппированный прогресс пользователя по типам домашних заданий с сервера.
// Использует users + homework_attempts + image_files, локальная БД пользователя здесь не читается.
QList<HomeworkTypeProgress> loadUserHomeworkTypeProgressFromServer(
    const QString& login,
    QString& errorMessage
    );

// Сохраняет результат проверки домашнего задания на сервер, чтобы MainScreen видел актуальный прогресс.
bool saveHomeworkAttemptToServer(
    const QString& login,
    int imageId,
    const QString& audioPath,
    const HomeworkCheckResult& result,
    QString& errorMessage
    );

#endif
