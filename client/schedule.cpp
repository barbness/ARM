#include "schedule.h"
#include "ui_schedule.h"

#include <algorithm>
#include <clocale>

#include <QDate>
#include <QDateEdit>
#include <QDebug>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSizePolicy>
#include <QTime>

#include "databasemanager.h"

namespace {

QString getMonthName(int month, const QString& caseType)
{
    if (caseType == "родительный") {
        switch (month) {
        case 1: return "Января";
        case 2: return "Февраля";
        case 3: return "Марта";
        case 4: return "Апреля";
        case 5: return "Мая";
        case 6: return "Июня";
        case 7: return "Июля";
        case 8: return "Августа";
        case 9: return "Сентября";
        case 10: return "Октября";
        case 11: return "Ноября";
        case 12: return "Декабря";
        default: return "Неизвестно";
        }
    }

    switch (month) {
    case 1: return "Январь";
    case 2: return "Февраль";
    case 3: return "Март";
    case 4: return "Апрель";
    case 5: return "Май";
    case 6: return "Июнь";
    case 7: return "Июль";
    case 8: return "Август";
    case 9: return "Сентябрь";
    case 10: return "Октябрь";
    case 11: return "Ноябрь";
    case 12: return "Декабрь";
    default: return "Неизвестно";
    }
}

void clearGridLayout(QGridLayout* layout)
{
    if (!layout) {
        return;
    }

    QLayoutItem* item = nullptr;
    while ((item = layout->takeAt(0)) != nullptr) {
        if (item->widget()) {
            delete item->widget();
        }
        delete item;
    }
}

void clearCalendar(QGridLayout* layout)
{
    if (!layout) {
        return;
    }

    QLayoutItem* item = nullptr;
    while ((item = layout->takeAt(0)) != nullptr) {
        if (item->widget()) {
            delete item->widget();
        }
        delete item;
    }
}

} // namespace

Schedule::Schedule(QWidget* parent)
    : QWidget(parent)
    , ui(new Ui::Schedule)
{
    setlocale(LC_ALL, "ru");
    ui->setupUi(this);

    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    connect(ui->dateEdit, &QDateEdit::dateChanged, this, &Schedule::changeDate);

    ui->gridLayout_zapisanoeVremya->setColumnStretch(0, 0);
    ui->gridLayout_zapisanoeVremya->setColumnStretch(1, 1);
    ui->gridLayout_zapisanoeVremya->setHorizontalSpacing(8);
    ui->gridLayout_zapisanoeVremya->setVerticalSpacing(8);

    ui->dateEdit->setDate(QDate::currentDate());
    changeDate();
}

Schedule::~Schedule()
{
    delete ui;
}

void Schedule::setCurrentLogin(const QString& login)
{
    currentLogin = login.trimmed();
}

QStringList Schedule::daySlots() const
{
    return {
        "09:00",
        "10:00",
        "11:00",
        "12:00",
        "13:00",
        "14:00",
        "15:00",
        "16:00",
        "17:00"
    };
}

QString Schedule::normalizeTime(const QString& time) const
{
    const QString trimmedTime = time.trimmed();

    QTime parsedTime = QTime::fromString(trimmedTime, "HH:mm");
    if (!parsedTime.isValid()) {
        parsedTime = QTime::fromString(trimmedTime, "H:mm");
    }
    if (!parsedTime.isValid()) {
        parsedTime = QTime::fromString(trimmedTime, "HH:mm:ss");
    }

    if (!parsedTime.isValid()) {
        return trimmedTime.left(5);
    }

    return parsedTime.toString("HH:mm");
}

bool Schedule::isTimeBusy(const QVector<ScheduleItem>& schedule, const QString& time) const
{
    const QString normalizedTime = normalizeTime(time);

    for (const ScheduleItem& item : schedule) {
        if (normalizeTime(item.time) == normalizedTime) {
            return true;
        }
    }

    return false;
}

void Schedule::createCalendar(QGridLayout* layout, QDate date)
{
    if (!layout || !date.isValid()) {
        return;
    }

    layout->setContentsMargins(0, 0, 0, 0);
    layout->setHorizontalSpacing(6);
    layout->setVerticalSpacing(6);

    layout->setColumnStretch(0, 0);
    layout->setColumnMinimumWidth(0, 48);

    for (int col = 1; col <= 6; ++col) {
        layout->setColumnStretch(col, 0);
        layout->setColumnMinimumWidth(col, 42);
    }

    for (int row = 0; row < 7; ++row) {
        layout->setRowStretch(row, 0);
        layout->setRowMinimumHeight(row, 42);
    }

    clearCalendar(layout);

    const QStringList weekDayTexts = { "ПН", "ВТ", "СР", "ЧТ", "ПТ", "СБ", "ВС" };
    const QStringList weekDayObjectNames = {
        "lable_PN",
        "lable_VT",
        "lable_SR",
        "lable_CH",
        "lable_PT",
        "lable_SB",
        "lable_VS"
    };

    for (int row = 0; row < weekDayTexts.size(); ++row) {
        QLabel* weekDayLabel = new QLabel(weekDayTexts[row], this);
        weekDayLabel->setObjectName(weekDayObjectNames[row]);
        weekDayLabel->setFixedSize(48, 42);
        weekDayLabel->setAlignment(Qt::AlignCenter);
        weekDayLabel->setStyleSheet(
            "font-size: 12pt;"
            "font-weight: 600;"
            "color: #57606a;"
            "background-color: transparent;"
            "border: none;"
            );

        layout->addWidget(weekDayLabel, row, 0, 1, 1, Qt::AlignCenter);
    }

    const int year = date.year();
    const int month = date.month();

    const QDate firstDay(year, month, 1);
    const int daysInMonth = firstDay.daysInMonth();
    const int firstDayOfWeek = firstDay.dayOfWeek() - 1;

    const QVector<QVector<ScheduleItem>> scheduleList = databasemanager::loadArrSchedule(month, year);
    const QVector<QString> colors = {
        "#8A2BE2",
        "#FF7777",
        "#CCFFCC",
        "#E6FFCC",
        "#F5FFCC",
        "#FFFFCC",
        "#FFE8CC",
        "#FFCCCC"
    };

    for (int day = 1; day <= daysInMonth; ++day) {
        const int dayOfWeek = (firstDayOfWeek + day - 1) % 7;
        const int weekNum = (firstDayOfWeek + day - 1) / 7;

        int busyness = 0;
        for (const QVector<ScheduleItem>& daySchedule : scheduleList) {
            if (!daySchedule.isEmpty() && daySchedule.first().date.day() == day) {
                busyness = daySchedule.size();
                break;
            }
        }

        QPushButton* button = new QPushButton(QString::number(day), this);
        connect(button, &QPushButton::clicked, this, &Schedule::dayBtnPressed);

        button->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        button->setFixedSize(42, 42);

        const int colorIndex = (busyness + 2 <= 7) ? busyness + 2 : 1;
        QString backgroundColor = colors[colorIndex];

        if (dayOfWeek == 5 || dayOfWeek == 6) {
            backgroundColor = "#fff0f0";
        }

        button->setStyleSheet(
            "QPushButton {"
            "   border: 1px solid #c0c0c0;"
            "   border-radius: 5px;"
            "   font-size: 14px;"
            "   text-align: center;"
            "   margin: 0px;"
            "   padding: 0px;"
            "   background-color: " + backgroundColor + ";"
            "}"
            "QPushButton:hover { background-color: #e0e8ff; }"
            );

        layout->addWidget(button, dayOfWeek, weekNum + 1, 1, 1, Qt::AlignCenter);
    }
}

void Schedule::changeDate()
{
    ui->label_month->setStyleSheet("font-size: 14pt; font-weight: bold;");
    ui->label_month->setAlignment(Qt::AlignLeft);
    ui->label_month->setText(getMonthName(ui->dateEdit->date().month(), "именительный"));

    createCalendar(ui->gridLayout_buttonCalendar, ui->dateEdit->date());
    closeRightPanel();
}

void Schedule::closeRightPanel()
{
    if (QPushButton* closeButton = ui->horizontalLayout_day->parentWidget()->findChild<QPushButton*>("closeButton")) {
        delete closeButton;
    }

    clearGridLayout(ui->gridLayout_zapisanoeVremya);

    ui->label_currentDay->clear();
    ui->label_currentMonth->clear();
    ui->label_day->clear();
}

void Schedule::dayBtnPressed()
{
    QPushButton* button = qobject_cast<QPushButton*>(sender());
    if (!button) {
        return;
    }

    const int day = button->text().toInt();
    const QDate currentMonthDate = ui->dateEdit->date();
    const QDate selectedDate(currentMonthDate.year(), currentMonthDate.month(), day);

    if (!selectedDate.isValid()) {
        QMessageBox::warning(this, "Ошибка", "Некорректная дата.");
        return;
    }

    const QVector<ScheduleItem> schedule = databasemanager::loadSchedule(selectedDate);

    ui->label_day->setStyleSheet("font-size: 22pt; font-weight: bold;");
    ui->label_day->setAlignment(Qt::AlignCenter);
    ui->label_day->setText("День: ");

    ui->label_currentDay->setStyleSheet("font-size: 22pt;");
    ui->label_currentDay->setAlignment(Qt::AlignCenter);
    ui->label_currentDay->setText(QString::number(day));

    ui->label_currentMonth->setStyleSheet("font-size: 22pt;");
    ui->label_currentMonth->setAlignment(Qt::AlignCenter);
    ui->label_currentMonth->setText(" " + getMonthName(selectedDate.month(), "родительный"));

    if (!ui->horizontalLayout_day->parentWidget()->findChild<QPushButton*>("closeButton")) {
        QPushButton* closeButton = new QPushButton("X", this);
        connect(closeButton, &QPushButton::clicked, this, &Schedule::closeRightPanel);

        closeButton->setObjectName("closeButton");
        closeButton->setMaximumSize(30, 30);
        closeButton->setMinimumSize(30, 30);
        closeButton->setStyleSheet(
            "QPushButton {"
            "   min-height: 0px;"
            "   padding: 0px;"
            "   text-align: center;"
            "   border-radius: 8px;"
            "   font-size: 20px;"
            "   font-weight: bold;"
            "   background-color: #ff6b6b;"
            "   color: white;"
            "}"
            "QPushButton:hover { background-color: #ff5252; }"
            );

        ui->horizontalLayout_day->addWidget(closeButton);
    }

    displayScheduleInRightPanel(schedule, selectedDate);
}

void Schedule::displayScheduleInRightPanel(const QVector<ScheduleItem>& schedule, const QDate& date)
{
    clearGridLayout(ui->gridLayout_zapisanoeVremya);

    const QStringList timeSlots = daySlots();

    for (int row = 0; row < timeSlots.size(); ++row) {
        const QString time = timeSlots[row];
        const bool busy = isTimeBusy(schedule, time);

        QLabel* timeLabel = new QLabel(time, this);
        timeLabel->setFixedWidth(90);
        timeLabel->setMinimumHeight(50);
        timeLabel->setAlignment(Qt::AlignCenter);
        timeLabel->setStyleSheet(
            "font-size: 14pt;"
            "font-weight: bold;"
            "background-color: #ffffff;"
            "border-radius: 12px;"
            "padding: 8px;"
            "border: 1px solid #d0d7de;"
            );

        ui->gridLayout_zapisanoeVremya->addWidget(timeLabel, row, 0);

        if (busy) {
            QLabel* busyLabel = new QLabel("Занято", this);
            busyLabel->setMinimumHeight(50);
            busyLabel->setAlignment(Qt::AlignCenter);
            busyLabel->setStyleSheet(
                "font-size: 14pt;"
                "font-weight: bold;"
                "color: #ff6b6b;"
                "background-color: #ffffff;"
                "border-radius: 12px;"
                "padding: 8px;"
                "border: 1px solid #ff6b6b;"
                );

            ui->gridLayout_zapisanoeVremya->addWidget(busyLabel, row, 1);
            continue;
        }

        QPushButton* freeButton = new QPushButton("Свободно", this);
        freeButton->setMinimumHeight(50);
        freeButton->setCursor(Qt::PointingHandCursor);
        freeButton->setStyleSheet(
            "QPushButton {"
            "   font-size: 14pt;"
            "   font-weight: bold;"
            "   color: #1f7a3f;"
            "   background-color: #ffffff;"
            "   border-radius: 12px;"
            "   padding: 8px;"
            "   border: 1px solid #7bd88f;"
            "   text-align: center;"
            "}"
            "QPushButton:hover { background-color: #eaffef; }"
            );

        connect(freeButton, &QPushButton::clicked, this, [this, date, time]() {
            sendAppointmentRequest(date, time);
        });

        ui->gridLayout_zapisanoeVremya->addWidget(freeButton, row, 1);
    }

    ui->gridLayout_zapisanoeVremya->setColumnStretch(0, 0);
    ui->gridLayout_zapisanoeVremya->setColumnStretch(1, 1);
}

void Schedule::sendAppointmentRequest(const QDate& date, const QString& time)
{
    if (currentLogin.trimmed().isEmpty()) {
        QMessageBox::warning(this, "Ошибка", "Не удалось определить текущего пользователя.");
        return;
    }

    const QMessageBox::StandardButton answer = QMessageBox::question(
        this,
        "Запись",
        QString("Записаться на занятие?\n\nДата: %1\nВремя: %2")
            .arg(date.toString("dd.MM.yyyy"))
            .arg(time),
        QMessageBox::Yes | QMessageBox::No
        );

    if (answer != QMessageBox::Yes) {
        return;
    }

    QString errorMessage;
    const bool ok = databasemanager::bookScheduleSlot(currentLogin, date, time, errorMessage);

    if (!ok) {
        QMessageBox::warning(this, "Ошибка", errorMessage.isEmpty() ? "Не удалось записаться на занятие." : errorMessage);
        return;
    }

    QMessageBox::information(this, "Готово", "Вы записаны на занятие.");

    // Сразу обновляем выбранный день и календарь, чтобы кнопка стала "Занято".
    displayScheduleInRightPanel(databasemanager::loadSchedule(date), date);
    createCalendar(ui->gridLayout_buttonCalendar, ui->dateEdit->date());
}
