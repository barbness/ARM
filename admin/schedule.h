#ifndef SCHEDULE_H
#define SCHEDULE_H

#include <QWidget>
#include <QDate>
#include <QGridLayout>
#include <QMap>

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
    void createCalendar(QGridLayout* Glayout, QDate date);
    bool isAdmin();

private slots:
    void dayBtnPressed();
    void changeDate();
    void closeRightPanel();
    void addInRightPanel();
    void goToUserProfile();

private:
    Ui::Schedule* ui;
    QMap<QString, int> userToIdMap; // ’ранит соответствие имени пользовател€ и его ID
    void loadUserMapping(); // «агружает соответствие имен и ID пользователей
    void displayScheduleInRightPanel(const QVector<ScheduleItem>& schedule);
    bool eventFilter(QObject* obj, QEvent* event) override;
    void goToUserProfileById(int userId, const QString& userName);

};

#endif // SCHEDULE_H