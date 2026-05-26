#pragma once

#include <QString>
#include <QVector>

struct TaskInfo
{
    QString title;
    QString time;
    QString score;
};

struct ProgressData
{
    QString bestTime;
    QString speechScore;
    QVector<TaskInfo> tasks;
};

QString getNextLessonTime();
ProgressData getProgressData();