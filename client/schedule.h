#ifndef SCHEDULE_H
#define SCHEDULE_H

#include <QWidget>
#include <QDate>
#include <QGridLayout>
#include <QStringList>

#include "databasemanager.h"

namespace Ui {
class Schedule;
}

class Schedule : public QWidget
{
    Q_OBJECT

public:
    explicit Schedule(QWidget* parent = nullptr);
    ~Schedule();

    void createCalendar(QGridLayout* layout, QDate date);
    void setCurrentLogin(const QString& login);

private slots:
    void dayBtnPressed();
    void changeDate();
    void closeRightPanel();

private:
    Ui::Schedule* ui;

    QString currentLogin;

    void displayScheduleInRightPanel(const QVector<ScheduleItem>& schedule, const QDate& date);

    QStringList daySlots() const;
    bool isTimeBusy(const QVector<ScheduleItem>& schedule, const QString& time) const;
    QString normalizeTime(const QString& time) const;

    void sendAppointmentRequest(const QDate& date, const QString& time);
};

#endif // SCHEDULE_H
