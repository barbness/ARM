// Network.h
#ifndef NETWORK_H
#define NETWORK_H

#include <QString>
#include <QJsonObject>

#include "databasemanager.h"

QJsonObject serverAnswerParser(QString jsonString);
QJsonArray strToArrJsonVal(QString jsonString);


QString selectFromServerDB(QString tableName, QString select, QString filter);
QString insertIntoServerDB(QString tableName, QString insertparam, QString values);
QString deleteFromServerDB(QString tableName, QString filter);
QString updateFromServerDB(QString tableName, QString setParam, QString filter);

QVector<QVector<ScheduleItem>> loadMonthScheduleFromServer(int month, int year, QString& errorMessage);

bool getIsServerStart(int wait);
bool startServer(int wait);

#endif