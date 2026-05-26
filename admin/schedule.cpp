#include "schedule.h"
#include "ui_schedule.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QDebug>
#include <QDate>
#include <QDateEdit>
#include <QMessageBox>
#include <QSizePolicy>

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QLineEdit>
#include <QComboBox>
#include <QLabel>
#include <QCursor>
#include <QMouseEvent>

#include <QMap> 
#include <algorithm>

#include "databasemanager.h"
#include "Network.h"

void sortScheduleByTime(QList<ScheduleItem>& schedule) {
    std::sort(schedule.begin(), schedule.end(), [](const ScheduleItem& a, const ScheduleItem& b) {
        return a.time < b.time;
        });
}

QString scheduleListToJsonPretty(const QList<ScheduleItem>& scheduleList) {
    QJsonArray jsonArray;

    for (const ScheduleItem& item : scheduleList) {
        QJsonObject jsonObject;
        jsonObject["day"] = item.date.day();
        jsonObject["time"] = item.time;
        jsonObject["user"] = item.user;

        jsonArray.append(jsonObject);
    }

    QJsonDocument jsonDoc(jsonArray);
    return QString(jsonDoc.toJson(QJsonDocument::Compact));
}

QString getMonthName(int month, const QString& case_type) {
    if (case_type == "родительный") {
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
    else if (case_type == "дательный") {
        switch (month) {
        case 1: return "Январю";
        case 2: return "Февралю";
        case 3: return "Марту";
        case 4: return "Апрелю";
        case 5: return "Маю";
        case 6: return "Июню";
        case 7: return "Июлю";
        case 8: return "Августу";
        case 9: return "Сентябрю";
        case 10: return "Октябрю";
        case 11: return "Ноябрю";
        case 12: return "Декабрю";
        default: return "Неизвестно";
        }
    }
    else if (case_type == "винительный") {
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
    else if (case_type == "творительный") {
        switch (month) {
        case 1: return "Январём";
        case 2: return "Февралём";
        case 3: return "Мартом";
        case 4: return "Апрелем";
        case 5: return "Маем";
        case 6: return "Июнем";
        case 7: return "Июлем";
        case 8: return "Августом";
        case 9: return "Сентябрём";
        case 10: return "Октябрём";
        case 11: return "Ноябрём";
        case 12: return "Декабрём";
        default: return "Неизвестно";
        }
    }
    else if (case_type == "предложный") {
        switch (month) {
        case 1: return "Январе";
        case 2: return "Феврале";
        case 3: return "Марте";
        case 4: return "Апреле";
        case 5: return "Мае";
        case 6: return "Июне";
        case 7: return "Июле";
        case 8: return "Августе";
        case 9: return "Сентябре";
        case 10: return "Октябре";
        case 11: return "Ноябре";
        case 12: return "Декабре";
        default: return "Неизвестно";
        }
    }
    else {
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

    return "Неизвестно";
}

void clearLayoutWidgets(QLayout* Glayout) {
    for (int i = Glayout->count() - 1; i >= 0; i--) {
        QLayoutItem* item = Glayout->itemAt(i);
        if (item->widget()) {
            delete item->widget();
        }
    }
}

void clearGridLayout(QGridLayout* layout) {
    if (!layout) return;

    QLayoutItem* item;
    while ((item = layout->takeAt(0)) != nullptr) {
        if (item->widget()) {
            delete item->widget();
        }
        delete item;
    }
}

void clearCalendar(QGridLayout* Glayout) {
    int row = Glayout->rowCount();
    int col = Glayout->columnCount();

    for (int r = 0; r < row; r++) {
        for (int c = 1; c < col; c++) {
            QLayoutItem* item = Glayout->itemAtPosition(r, c);
            if (item && item->widget()) {
                delete item->widget();
            }
        }
    }
}

void Schedule::loadUserMapping() {
    userToIdMap.clear();

    QJsonArray userIds = strToArrJsonVal(selectFromServerDB("user_forms", "user_id", "1=1"));
    QJsonArray userNames = strToArrJsonVal(selectFromServerDB("user_forms", "parent_full_name", "1=1"));

    for (int i = 0; i < userIds.size() && i < userNames.size(); i++) {
        int id = userIds[i].toArray()[0].toInt();
        QString name = userNames[i].toString();
        userToIdMap[name] = id;
        qDebug() << "Mapped user:" << name << "-> ID:" << id;
    }
}

int getUserIdByNameFromMap(const QString& userName, const QMap<QString, int>& userMap) {
    return userMap.value(userName, -1);
}


QString getUserNameById(int userId)
{
    if (userId <= 0) {
        return QString();
    }

    QString errorMessage;

    // Запрашиваем данные пользователя с сервера
    QString answer = selectFromServerDB(
        "users JOIN user_forms ON users.id = user_forms.user_id",
        "user_forms.child_full_name, user_forms.parent_full_name, users.login",
        "users.id = " + QString::number(userId) +
        " ORDER BY user_forms.id DESC LIMIT 1"
    );

    QJsonDocument doc = QJsonDocument::fromJson(answer.toUtf8());
    if (doc.isArray() && !doc.array().isEmpty()) {
        QJsonArray rows = doc.array();
        QJsonValue firstRow = rows.first();

        if (firstRow.isArray()) {
            QJsonArray row = firstRow.toArray();
            // child_full_name, parent_full_name, login
            if (row.size() >= 1) {
                QString childName = row[0].toString().trimmed();
                if (!childName.isEmpty()) {
                    return childName;
                }
            }
            if (row.size() >= 2) {
                QString parentName = row[1].toString().trimmed();
                if (!parentName.isEmpty()) {
                    return parentName;
                }
            }
            if (row.size() >= 3) {
                QString login = row[2].toString().trimmed();
                if (!login.isEmpty()) {
                    return login;
                }
            }
        }
        else if (firstRow.isObject()) {
            QJsonObject obj = firstRow.toObject();
            QString childName = obj.value("child_full_name").toString().trimmed();
            if (!childName.isEmpty()) {
                return childName;
            }
            QString parentName = obj.value("parent_full_name").toString().trimmed();
            if (!parentName.isEmpty()) {
                return parentName;
            }
            QString login = obj.value("login").toString().trimmed();
            if (!login.isEmpty()) {
                return login;
            }
        }
    }

    // Если не нашли, возвращаем строку с ID
    return QString("Пользователь #%1").arg(userId);
}

void Schedule::displayScheduleInRightPanel(const QVector<ScheduleItem>& schedule) {
    clearGridLayout(ui->gridLayout_zapisanoeVremya);

    int row = 0;
    bool adminMode = isAdmin();

    // Устанавливаем единую высоту для всех строк
    for (int i = 0; i < schedule.size() + 1; i++) {
        ui->gridLayout_zapisanoeVremya->setRowMinimumHeight(i, 60);
        ui->gridLayout_zapisanoeVremya->setRowStretch(i, 0);
    }

    for (const ScheduleItem& sch : schedule) {
        // Создаем контейнер для всей строки
        QWidget* rowWidget = new QWidget(this);
        rowWidget->setMinimumHeight(60);
        rowWidget->setMaximumHeight(60);
        rowWidget->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

        QHBoxLayout* rowLayout = new QHBoxLayout(rowWidget);
        rowLayout->setContentsMargins(0, 0, 0, 0);
        rowLayout->setSpacing(8);

        // Блок со временем - фиксированная ширина
        QLabel* label_time = new QLabel(sch.time, this);
        label_time->setFixedWidth(80);
        label_time->setMinimumHeight(50);
        label_time->setMaximumHeight(50);
        label_time->setStyleSheet(
            "font-size: 14pt;"
            "font-weight: bold; "
            "background-color: #ffffff;"
            "border-radius: 12px;"
            "padding: 12px 8px;"
            "border: 1px solid #d0d7de;"
        );
        label_time->setAlignment(Qt::AlignCenter);

        if (adminMode) {
            // Блок с именем пользователя - растягивается
            QWidget* userContainer = new QWidget(this);
            userContainer->setMinimumHeight(50);
            userContainer->setMaximumHeight(50);
            userContainer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

            QHBoxLayout* userLayout = new QHBoxLayout(userContainer);
            userLayout->setContentsMargins(8, 0, 8, 0);
            userLayout->setSpacing(8);

            QString er;

            // Создаем гиперссылку на имя пользователя
            QLabel* label_user = new QLabel(QString("<a href='user://%1' style='color: #2c3e50; text-decoration: none;'>%2</a>")
                .arg(getUserIdByNameFromMap(sch.user, userToIdMap))
                .arg(getUserNameById(databasemanager::getUserIdByLogin( sch.user, er))), this);

            label_user->setStyleSheet(
                "QLabel {"
                "   font-size: 14pt;"
                "   font-weight: bold;"
                "   background-color: #ffffff;"
                "   border-radius: 12px;"
                "   padding: 12px 8px;"
                "   border: 1px solid #d0d7de;"
                "}"
                "QLabel:hover {"
                "   background-color: #eef3ff;"
                "   border: 1px solid #8ab4f8;"
                "}"
            );
            label_user->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
            label_user->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
            label_user->setTextFormat(Qt::RichText);
            label_user->setCursor(QCursor(Qt::PointingHandCursor));

            // Сохраняем ID пользователя в свойство
            int userId = getUserIdByNameFromMap(sch.user, userToIdMap);
            label_user->setProperty("userId", userId);
            label_user->setProperty("userName", sch.user);

            // Подключаем сигнал нажатия на гиперссылку
            label_user->installEventFilter(this);

            userLayout->addWidget(label_user, 1);

            rowLayout->addWidget(label_time, 0);
            rowLayout->addWidget(userContainer, 1);
        }

        ui->gridLayout_zapisanoeVremya->addWidget(rowWidget, row, 0, 1, 2);
        row++;
    }

    // Добавляем растяжение вниз
    if (schedule.isEmpty()) {
        ui->gridLayout_zapisanoeVremya->setRowStretch(0, 1);
    }
    else {
        ui->gridLayout_zapisanoeVremya->setRowStretch(row, 1);
    }
}

bool Schedule::eventFilter(QObject* obj, QEvent* event) {
    if (event->type() == QEvent::MouseButtonPress) {
        QLabel* label = qobject_cast<QLabel*>(obj);
        if (label && label->property("userId").isValid()) {
            QMouseEvent* mouseEvent = dynamic_cast<QMouseEvent*>(event);
            if (mouseEvent && mouseEvent->button() == Qt::LeftButton) {
                int userId = label->property("userId").toInt();
                QString userName = label->property("userName").toString();
                goToUserProfileById(userId, userName);
                return true;
            }
        }
    }
    return QWidget::eventFilter(obj, event);
}

void Schedule::goToUserProfileById(int userId, const QString& userName) {
    if (userId != -1) {
        qDebug() << "Переход в профиль пользователя:" << userName << "ID:" << userId;
        QMessageBox::information(this, "Профиль",
            QString("Открытие профиля пользователя:\n%1\nID: %2").arg(userName).arg(userId));
        // Здесь вы можете добавить код для открытия профиля пользователя
    }
    else {
        QMessageBox::warning(this, "Ошибка",
            QString("Не удалось найти ID пользователя для: %1").arg(userName));
    }
}

void Schedule::goToUserProfile() {
    QPushButton* btn = qobject_cast<QPushButton*>(sender());
    if (btn) {
        int userId = btn->property("userId").toInt();
        QString userName = btn->property("userName").toString();
        goToUserProfileById(userId, userName);
    }
}

void Schedule::createCalendar(QGridLayout* Glayout, QDate date) {
    loadUserMapping();

    Glayout->setContentsMargins(0, 0, 0, 0);
    Glayout->setHorizontalSpacing(6);
    Glayout->setVerticalSpacing(6);

    Glayout->setColumnStretch(0, 0);
    Glayout->setColumnMinimumWidth(0, 48);

    for (int col = 1; col <= 6; col++) {
        Glayout->setColumnStretch(col, 0);
        Glayout->setColumnMinimumWidth(col, 42);
    }

    for (int row = 0; row < 7; row++) {
        Glayout->setRowStretch(row, 0);
        Glayout->setRowMinimumHeight(row, 42);
    }

    clearCalendar(Glayout);

    int year = date.year();
    int month = date.month();

    QDate firstDay(year, month, 1);
    int daysInMonth = firstDay.daysInMonth();
    int firstDayOfWeek = firstDay.dayOfWeek() - 1;

    QVector<QVector<ScheduleItem>> scheduleList = databasemanager::loadArrSchedule(month, year);

    // Создаем map для быстрого доступа
    QMap<int, int> busynessByDay;
    for (const QVector<ScheduleItem>& daySchedule : scheduleList) {
        if (!daySchedule.isEmpty()) {
            int day = daySchedule[0].date.day();
            busynessByDay[day] = daySchedule.size();
        }
    }

    // Ваши оригинальные цвета
    QVector<QString> colors = {
        "#8A2BE2",  // 0
        "#FF7777",  // 1
        "#CCFFCC",  // 2
        "#E6FFCC",  // 3
        "#F5FFCC",  // 4
        "#FFFFCC",  // 5
        "#FFE8CC",  // 6
        "#FFCCCC",  // 7
        "#FFAAAA",  // 8
        "#FF8888"   // 9
    };

    for (int day = 1; day <= daysInMonth; day++) {
        int dayOfWeek = (firstDayOfWeek + day - 1) % 7;
        int weekNum = (firstDayOfWeek + day - 1) / 7;

        QPushButton* button = new QPushButton(QString::number(day), this);
        connect(button, &QPushButton::clicked, this, &Schedule::dayBtnPressed);

        button->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        button->setFixedSize(42, 42);

        int busyness = busynessByDay.value(day, 0);

        // Безопасное получение индекса
        int colorIndex = qMin(busyness + 2, colors.size() - 1);

        QString styleSheet = QString(
            "QPushButton {"
            "   border: 1px solid #c0c0c0;"
            "   border-radius: 5px;"
            "   font-size: 14px;"
            "   text-align: center;"
            "   margin: 0px;"
            "   padding: 0px;"
            "   background-color: %1;"
            "}"
            "QPushButton:hover { background-color: #e0e8ff; }"
        ).arg(colors[colorIndex]);

        if (dayOfWeek == 5 || dayOfWeek == 6) {
            styleSheet +=
                "QPushButton { background-color: #fff0f0; }"
                "QPushButton:hover { background-color: #ffe0e0; }";
        }

        button->setStyleSheet(styleSheet);

        if (busyness > 0) {
            button->setToolTip(QString("Записей: %1").arg(busyness));
        }

        Glayout->addWidget(button, dayOfWeek, weekNum + 1, 1, 1, Qt::AlignCenter);
    }
}
bool Schedule::isAdmin() {
    return 1;
}



Schedule::Schedule(QWidget* parent) : QWidget(parent), ui(new Ui::Schedule) {
    setlocale(LC_ALL, "ru");
    ui->setupUi(this);
    
    // connect(ui->adminBtn, &QPushButton::clicked, this, &Schedule::switchMode);

    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    QDateEdit* selectDate = ui->dateEdit;
    connect(selectDate, &QDateEdit::userDateChanged, this, &Schedule::changeDate);

    QDate today = QDate::currentDate();
    selectDate->setDate(today);

    loadUserMapping();

    // Настройка gridLayout_zapisanoeVremya для правильного отображения
    ui->gridLayout_zapisanoeVremya->setColumnStretch(0, 0);
    ui->gridLayout_zapisanoeVremya->setColumnStretch(1, 1);
    ui->gridLayout_zapisanoeVremya->setHorizontalSpacing(8);
    ui->gridLayout_zapisanoeVremya->setVerticalSpacing(8);

    // Устанавливаем eventFilter для обработки кликов по гиперссылкам
    installEventFilter(this);
}


void Schedule::closeRightPanel() {
    auto closeButton = ui->horizontalLayout_day->parentWidget()->findChild<QPushButton*>("closeButton");
    if (closeButton) delete closeButton;
    auto addButton = ui->horizontalLayout_day->parentWidget()->findChild<QPushButton*>("addButton");
    if (addButton) delete addButton;

    QGridLayout* Glayout = ui->gridLayout_zapisanoeVremya;
    for (int i = Glayout->count() - 1; i >= 0; i--) {
        QLayoutItem* item = Glayout->itemAt(i);
        if (item->widget()) {
            delete item->widget();
        }
    }

    for (int i = 0; i < 10; i++) {
        Glayout->setRowStretch(i, 0);
        Glayout->setRowMinimumHeight(i, 0);
    }

    ui->label_currentDay->setText("");
    ui->label_currentMonth->setText("");
    ui->label_day->setText("");
}

//void Schedule::switchMode() {
//    QPushButton* btn = ui->adminBtn;
//    if (btn->text() == "стать админом") {
//        btn->setText("стать нищим");
//    }
//    else if (btn->text() == "стать нищим") {
//        btn->setText("стать админом");
//    }
//
//    if (!ui->label_currentDay->text().isEmpty()) {
//        int day = ui->label_currentDay->text().toInt();
//        QDate date = ui->dateEdit->date();
//        QVector<ScheduleItem> schedule = databasemanager::loadSchedule(day, date.month(), date.year());
//        displayScheduleInRightPanel(schedule);
//
//        if (isAdmin()) {
//            if (!ui->verticalLayout_schedule->parentWidget()->findChild<QPushButton*>("addButton")) {
//                QPushButton* addButton = new QPushButton("Добавить", this);
//                connect(addButton, &QPushButton::clicked, this, &Schedule::addInRightPanel);
//                addButton->setObjectName("addButton");
//                addButton->setMaximumSize(60000, 60);
//                addButton->setMinimumSize(80, 40);
//                addButton->setFixedHeight(40);
//                addButton->setStyleSheet(
//                    "QPushButton {"
//                    "   border: 1px solid #c0c0c0;"
//                    "   border-radius: 5px;"
//                    "   font-size: 14px;"
//                    "   text-align: center;"
//                    "   margin: 5;"
//                    "   background-color: #4CAF50;"
//                    "   color: white;"
//                    "}"
//                    "QPushButton:hover { background-color: #45a049; }"
//                );
//                QVBoxLayout* Hlayout = ui->verticalLayout_schedule;
//                Hlayout->addWidget(addButton);
//            }
//        }
//        else {
//            QPushButton* addButton = ui->verticalLayout_schedule->parentWidget()->findChild<QPushButton*>("addButton");
//            if (addButton) {
//                delete addButton;
//            }
//        }
//    }
//}

void Schedule::changeDate() {
    ui->label_month->setStyleSheet("font-size: 14pt; font-weight: bold;");
    ui->label_month->setAlignment(Qt::AlignLeft);

    ui->label_month->setText(getMonthName(ui->dateEdit->date().month(), "именительный"));
    createCalendar(ui->gridLayout_buttonCalendar, ui->dateEdit->date());
}

void Schedule::addInRightPanel() {
    QDialog dialog(this);
    dialog.setWindowTitle("Ввод данных");
    dialog.resize(350, 250);

    QVBoxLayout* layout = new QVBoxLayout(&dialog);
    QHBoxLayout* hl = new QHBoxLayout();

    QTimeEdit* timeLineEdit = new QTimeEdit(&dialog);
    timeLineEdit->setFixedHeight(35);

    QComboBox* comboBox = new QComboBox(&dialog);
    comboBox->setFixedHeight(35);
    comboBox->addItem("Выбрать: ");

    QJsonArray ids = strToArrJsonVal(selectFromServerDB("user_forms", "user_id", "1=1"));
    QJsonArray names = strToArrJsonVal(selectFromServerDB("user_forms", "parent_full_name", "1=1"));

    userToIdMap.clear();
    for (int i = 0; i < ids.size(); i++) {
        int id = ids[i].toArray()[0].toInt();
        QString name = names[i].toString();
        comboBox->addItem(name, id);
        userToIdMap[name] = id;
    }

    timeLineEdit->setTime(QTime(13, 0));

    QPushButton* okButton = new QPushButton("Ок", &dialog);
    okButton->setFixedHeight(35);
    QPushButton* cancelButton = new QPushButton("Отмена", &dialog);
    cancelButton->setFixedHeight(35);

    okButton->setEnabled(false);

    auto checkFields = [&]() {
        bool isFilled = !timeLineEdit->text().isEmpty() && !(comboBox->currentText() == "Выбрать: ");
        okButton->setEnabled(isFilled);
        };

    connect(timeLineEdit, &QTimeEdit::timeChanged, &dialog, checkFields);
    connect(comboBox, &QComboBox::currentTextChanged, &dialog, checkFields);

    QGridLayout* grid = new QGridLayout();
    grid->setVerticalSpacing(10);
    grid->setHorizontalSpacing(10);

    layout->addStretch();
    layout->addLayout(grid);
    layout->addStretch();
    layout->addLayout(hl);
    layout->addStretch();

    QLabel* dayLabel = new QLabel("День: " + QString::number(ui->label_currentDay->text().toInt()) +
        "   Месяц: " + QString::number(ui->dateEdit->date().month()), &dialog);
    dayLabel->setAlignment(Qt::AlignCenter);
    dayLabel->setStyleSheet("font-size: 12pt; font-weight: bold;");
    grid->addWidget(dayLabel, 0, 0, 1, 2);

    QLabel* timeLabel = new QLabel("Время:", &dialog);
    timeLabel->setAlignment(Qt::AlignRight);
    grid->addWidget(timeLabel, 1, 0);
    grid->addWidget(timeLineEdit, 1, 1);

    QLabel* nameLabel = new QLabel("Имя:", &dialog);
    nameLabel->setAlignment(Qt::AlignRight);
    grid->addWidget(nameLabel, 2, 0);
    grid->addWidget(comboBox, 2, 1);

    hl->addStretch();
    hl->addWidget(okButton);
    hl->addWidget(cancelButton);
    hl->addStretch();

    connect(okButton, &QPushButton::clicked, &dialog, &QDialog::accept);
    connect(cancelButton, &QPushButton::clicked, &dialog, &QDialog::reject);

    if ((dialog.exec() == QDialog::Accepted)) {
        QDate dateEdit = ui->dateEdit->date();
        QDate date(dateEdit.year(), dateEdit.month(), ui->label_currentDay->text().toInt());

        QString selectedUser = comboBox->currentText();
        QVector<ScheduleItem> schedule = databasemanager::loadSchedule(date);

        QList<ScheduleItem> scheduleList;
        for (const ScheduleItem& item : schedule) {
            scheduleList.append(item);
        }
        scheduleList.append(ScheduleItem(date, timeLineEdit->text(), selectedUser));

        if (scheduleList.size() == 1) {
            QString serverAnswer = insertIntoServerDB(
                "schedule",
                "day, month, year, schedule",
                QString::number(date.day()) + ", " +
                QString::number(date.month()) + ", " +
                QString::number(date.year()) + ", " +
                scheduleListToJsonPretty(scheduleList)
            );
            QJsonObject sap = serverAnswerParser(serverAnswer);

            if (!(sap.value("status").toString() == "success")) {
                qDebug() << sap.value("[ERROR]");
                qDebug() << "\t" << sap.value("status").toString();
                qDebug() << "\t" << sap.value("error").toString();
                qDebug() << "\t" << sap.value("error_type").toString();
            }
        }
        else {
            updateFromServerDB(
                "schedule",
                "\"schedule\"=\'" + scheduleListToJsonPretty(scheduleList) + "\'",
                "\"day\"=" + QString::number(date.day())
                + " AND \"month\"=" + QString::number(date.month())
                + " AND \"year\"=" + QString::number(date.year())
            );
        }

        QVector<ScheduleItem> updatedSchedule = databasemanager::loadSchedule(date);
        displayScheduleInRightPanel(updatedSchedule);

        clearCalendar(ui->gridLayout_buttonCalendar);
        createCalendar(ui->gridLayout_buttonCalendar, date);
    }
}

void Schedule::dayBtnPressed() {
    QPushButton* btn = qobject_cast<QPushButton*>(sender());

    QString day = btn->text();
    QDate date = ui->dateEdit->date();
    QVector<ScheduleItem> schedule = databasemanager::loadSchedule(day.toInt(), date.month(), date.year());

    QLabel* lable_day = ui->label_day;
    lable_day->setStyleSheet("font-size: 22pt; font-weight: bold;");
    lable_day->setAlignment(Qt::AlignCenter);
    lable_day->setText("День: ");

    QLabel* lable_curDay = ui->label_currentDay;
    lable_curDay->setStyleSheet("font-size: 22pt;");
    lable_curDay->setAlignment(Qt::AlignCenter);
    lable_curDay->setText(day);

    QLabel* lable_curMon = ui->label_currentMonth;
    lable_curMon->setText(" " + getMonthName(date.month(), "родительный"));

    lable_curMon->setStyleSheet("font-size: 22pt;");
    lable_curMon->setAlignment(Qt::AlignCenter);

    if (isAdmin() && !ui->verticalLayout_schedule->parentWidget()->findChild<QPushButton*>("addButton")) {
        QPushButton* addButton = new QPushButton("Добавить", this);
        connect(addButton, &QPushButton::clicked, this, &Schedule::addInRightPanel);
        addButton->setObjectName("addButton");
        addButton->setMaximumSize(60000, 60);
        addButton->setMinimumSize(80, 40);
        addButton->setFixedHeight(40);
        addButton->setStyleSheet(
            "QPushButton {"
            "   border: 1px solid #c0c0c0;"
            "   border-radius: 5px;"
            "   font-size: 14px;"
            "   text-align: center;"
            "   margin: 5;"
            "   background-color: #4CAF50;"
            "   color: white;"
            "}"
            "QPushButton:hover { background-color: #45a049; }"
        );
        QVBoxLayout* Hlayout = ui->verticalLayout_schedule;
        Hlayout->addWidget(addButton);
    }


    if (!ui->horizontalLayout_day->parentWidget()->findChild<QPushButton*>("closeButton")) {
        QPushButton* closeButton = new QPushButton("X", this);
        connect(closeButton, &QPushButton::clicked, this, &Schedule::closeRightPanel);
        closeButton->setObjectName("closeButton");
        closeButton->setMaximumSize(30, 30);
        closeButton->setMinimumSize(30, 30);
        closeButton->setStyleSheet(
            "QPushButton {"
            "   min-height: 0px;"
            "   padding: 0px 0px; "
            "   text-align: center;"
            "   border-radius: 8px;"
            "   font-size: 20px;"
            "   font-weight: bold;"
            "   background-color: #ff6b6b;"
            "   color: white;"
            "}"
            "QPushButton:hover {"
            "   background-color: #ff5252;"
            "}"
        );
        QHBoxLayout* Hlayout = ui->horizontalLayout_day;
        Hlayout->addWidget(closeButton);
    }

    displayScheduleInRightPanel(schedule);
}

Schedule::~Schedule() {
    delete ui;
}