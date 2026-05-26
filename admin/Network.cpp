// Network.cpp
#include "Network.h"

#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QUrl>
#include <QUrlQuery>
#include <QEventLoop>
#include <QApplication>
#include <QDebug>
#include <QTimer>
#include <QProcess>
#include <QThread>
#include <QFile>
#include <QCoreApplication>
#include <QTcpSocket>
#include <QJsonObject>
#include <QJsonArray>


QJsonObject serverAnswerParser(QString jsonString) {
    if (jsonString == "[]") return QJsonObject();

    QJsonParseError parseError;
    QJsonDocument doc = QJsonDocument::fromJson(jsonString.toUtf8(), &parseError);

    if (parseError.error != QJsonParseError::NoError) {
        // qDebug() << jsonString << "Error JSON parsing:" << parseError.errorString();

        QString error =
            "{"
            "\"status\": \"error\","
            "\"error\": \"" + jsonString + "\n" + parseError.errorString() + "\","
            "\"error_type\": \"func error\""
            "}";

        QJsonDocument jsonError = QJsonDocument::fromJson(error.toUtf8());

        return jsonError.object();
    }
    if (!doc.isObject()) {
        QString error =
            "{"
            "\"status\": \"error\","
            "\"error\": \"" + jsonString + "\n" + " \"main element not object\","
            "\"error_type\": \"func error\""
            "}";

        QJsonDocument jsonError = QJsonDocument::fromJson(error.toUtf8());
        return jsonError.object();

    }
    return doc.object();
}
QJsonArray strToArrJsonVal(QString jsonString) {
    if (jsonString == "[]") return QJsonArray();

    QJsonParseError parseError;
    QJsonDocument doc = QJsonDocument::fromJson(jsonString.toUtf8(), &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        qDebug() << jsonString << "Ошибка парсинга JSON:" << parseError.errorString();
        return QJsonArray();
    }
    if (!doc.isArray()) {
        qDebug() << doc << "main element not array"; // << "Корневой элемент не является массивом";
        return QJsonArray();
    }
    return doc.array();
}


QString selectFromServerDB(QString tableName, QString selectParam, QString filter) {
    QUrl url("http://127.0.0.1:2000/get_data");
    QUrlQuery query;
    query.addQueryItem("table", tableName);
    query.addQueryItem("selectParam", selectParam);
    query.addQueryItem("filter", filter);
    url.setQuery(query);

    QNetworkRequest request(url);
    QNetworkAccessManager manager;
    QNetworkReply* reply = manager.get(request);

    QEventLoop loop;
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    loop.exec();

    QString result = reply->readAll();
    reply->deleteLater();

    return result;
}

QString insertIntoServerDB(QString tableName, QString insertparam, QString values) {
    QUrl url("http://127.0.0.1:2000/post_data");
    QUrlQuery query;
    query.addQueryItem("table", tableName);
    query.addQueryItem("insertparam", insertparam);
    query.addQueryItem("values", values);
    url.setQuery(query);

    QNetworkRequest request(url);
    QNetworkAccessManager manager;
    QNetworkReply* reply = manager.get(request);

    QEventLoop loop;
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    loop.exec();

    QString result = reply->readAll();
    reply->deleteLater();

    return result;
}

QString deleteFromServerDB(QString tableName, QString filter) {
    QUrl url("http://127.0.0.1:2000/delete_data");
    QUrlQuery query;

    query.addQueryItem("table", tableName);
    query.addQueryItem("filter", filter);
    url.setQuery(query);

    QNetworkRequest request(url);
    QNetworkAccessManager manager;
    QNetworkReply* reply = manager.get(request);

    QEventLoop loop;
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    loop.exec();

    QString result = reply->readAll();
    reply->deleteLater();

    return result;
}

QString updateFromServerDB(QString tableName, QString setParam, QString filter) {
    QUrl url("http://127.0.0.1:2000/update_data");
    QUrlQuery query;

    query.addQueryItem("table", tableName);
    query.addQueryItem("setParam", setParam);
    query.addQueryItem("filter", filter);
    url.setQuery(query);

    QNetworkRequest request(url);
    QNetworkAccessManager manager;
    QNetworkReply* reply = manager.get(request);

    QEventLoop loop;
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    loop.exec();

    QString result = reply->readAll();
    reply->deleteLater();

    return result;
}


void appendScheduleItemsFromArray(const QJsonArray& array, const QDate& rowDate, QVector<ScheduleItem>& result)
{
    for (const QJsonValue& value : array) {
        if (value.isArray()) {
            appendScheduleItemsFromArray(value.toArray(), rowDate, result);
            continue;
        }

        if (!value.isObject()) {
            continue;
        }

        const QJsonObject object = value.toObject();
        const QString time = object.value("time").toString().trimmed();

        if (time.isEmpty()) {
            continue;
        }

        const int day = object.value("day").toInt(rowDate.day());
        const QDate itemDate(rowDate.year(), rowDate.month(), day);
        const QString user = object.value("user").toString();

        if (itemDate.isValid()) {
            result.append(ScheduleItem(itemDate, time, user));
        }
    }
}

QVector<ScheduleItem> parseScheduleJson(const QString& jsonString, const QDate& rowDate)
{
    QVector<ScheduleItem> result;

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(jsonString.toUtf8(), &parseError);

    if (parseError.error != QJsonParseError::NoError) {
        qDebug() << "Ошибка парсинга JSON расписания:" << parseError.errorString();
        return result;
    }

    if (document.isArray()) {
        appendScheduleItemsFromArray(document.array(), rowDate, result);
        return result;
    }

    if (!document.isObject()) {
        return result;
    }

    const QJsonObject object = document.object();

    if (object.value("schedule").isArray()) {
        appendScheduleItemsFromArray(object.value("schedule").toArray(), rowDate, result);
    }
    else if (object.value("time").isString()) {
        const QString time = object.value("time").toString().trimmed();
        if (!time.isEmpty()) {
            result.append(ScheduleItem(rowDate, time, object.value("user").toString()));
        }
    }

    return result;
}

QString makeFriendlyServerError(const QString& errorText)
{
    if (errorText.contains("Driver not loaded", Qt::CaseInsensitive)) {
        return "Сервер не смог открыть базу данных: SQL-драйвер не загружен. "
            "Это исправляется на стороне server.py/серверной БД. "
            "Исходная ошибка: " + errorText;
    }

    if (errorText.contains("Connection refused", Qt::CaseInsensitive)) {
        return "Соединение отклонено: сервер по указанному адресу/порту не запущен "
            "или адрес указан неверно. Исходная ошибка: " + errorText;
    }

    return errorText;
}

QJsonDocument parseServerJson(const QString& answer, QString& errorMessage)
{
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(answer.toUtf8(), &parseError);

    if (parseError.error != QJsonParseError::NoError) {
        errorMessage = "Сервер вернул некорректный JSON: " + parseError.errorString();
        return QJsonDocument();
    }

    if (document.isObject()) {
        const QJsonObject object = document.object();
        if (object.value("status").toString() == "error") {
            errorMessage = makeFriendlyServerError(object.value("error").toString("Ошибка сервера."));
        }
    }

    return document;
}

int jsonInt(const QJsonValue& value, int defaultValue = -1)
{
    if (value.isDouble()) {
        return value.toInt(defaultValue);
    }

    if (value.isString()) {
        bool ok = false;
        const int parsedValue = value.toString().toInt(&ok);
        return ok ? parsedValue : defaultValue;
    }

    return defaultValue;
}

QDate parseScheduleDate(const QString& text)
{
    QDate date = QDate::fromString(text, "yyyy-MM-dd");
    if (date.isValid()) {
        return date;
    }

    date = QDate::fromString(text, "dd.MM.yyyy");
    if (date.isValid()) {
        return date;
    }

    date = QDate::fromString(text, "d.M.yyyy");
    if (date.isValid()) {
        return date;
    }

    date = QDate::fromString(text, Qt::ISODate);
    if (date.isValid()) {
        return date;
    }

    return QDate();
}

void appendServerScheduleRow(const QJsonValue& rowValue, int month, int year, QVector<QVector<ScheduleItem>>& result)
{
    int rowDay = -1;
    int rowMonth = -1;
    int rowYear = -1;
    QString scheduleJson;

    if (rowValue.isArray()) {
        const QJsonArray row = rowValue.toArray();

        // Новый формат таблицы schedule:
        // SELECT day, month, year, schedule -> [day, month, year, schedule]
        if (row.size() >= 4) {
            rowDay = jsonInt(row.at(0));
            rowMonth = jsonInt(row.at(1));
            rowYear = jsonInt(row.at(2));

            if (row.at(3).isString()) {
                scheduleJson = row.at(3).toString();
            }
            else if (row.at(3).isArray()) {
                scheduleJson = QString::fromUtf8(QJsonDocument(row.at(3).toArray()).toJson(QJsonDocument::Compact));
            }
            else if (row.at(3).isObject()) {
                scheduleJson = QString::fromUtf8(QJsonDocument(row.at(3).toObject()).toJson(QJsonDocument::Compact));
            }
        }
        // Старый формат оставлен как fallback, чтобы приложение не падало,
        // если сервер временно вернул старые поля: [date, schedule].
        else if (row.size() >= 2) {
            const QDate oldDate = parseScheduleDate(row.at(0).toString());
            if (oldDate.isValid()) {
                rowDay = oldDate.day();
                rowMonth = oldDate.month();
                rowYear = oldDate.year();
            }

            if (row.at(1).isString()) {
                scheduleJson = row.at(1).toString();
            }
            else if (row.at(1).isArray()) {
                scheduleJson = QString::fromUtf8(QJsonDocument(row.at(1).toArray()).toJson(QJsonDocument::Compact));
            }
            else if (row.at(1).isObject()) {
                scheduleJson = QString::fromUtf8(QJsonDocument(row.at(1).toObject()).toJson(QJsonDocument::Compact));
            }
        }
    }
    else if (rowValue.isObject()) {
        const QJsonObject row = rowValue.toObject();

        rowDay = jsonInt(row.value("day"));
        rowMonth = jsonInt(row.value("month"));
        rowYear = jsonInt(row.value("year"));

        // Fallback для старого поля date.
        if (rowDay < 1 || rowMonth < 1 || rowYear < 1) {
            const QDate oldDate = parseScheduleDate(row.value("date").toString());
            if (oldDate.isValid()) {
                rowDay = oldDate.day();
                rowMonth = oldDate.month();
                rowYear = oldDate.year();
            }
        }

        if (row.value("schedule").isString()) {
            scheduleJson = row.value("schedule").toString();
        }
        else if (row.value("schedule").isArray()) {
            scheduleJson = QString::fromUtf8(QJsonDocument(row.value("schedule").toArray()).toJson(QJsonDocument::Compact));
        }
        else if (row.value("schedule").isObject()) {
            scheduleJson = QString::fromUtf8(QJsonDocument(row.value("schedule").toObject()).toJson(QJsonDocument::Compact));
        }
    }

    const QDate rowDate(rowYear, rowMonth, rowDay);

    if (!rowDate.isValid() || rowDate.month() != month || rowDate.year() != year) {
        return;
    }

    const QVector<ScheduleItem> daySchedule = parseScheduleJson(scheduleJson, rowDate);

    if (!daySchedule.isEmpty()) {
        result.append(daySchedule);
    }
}

QVector<QVector<ScheduleItem>> loadMonthScheduleFromServer(int month, int year, QString& errorMessage)
{
    QVector<QVector<ScheduleItem>> result;

    if ((month < 1) || (month > 12) || (year < 1)) {
        errorMessage = "Некорректный месяц или год.";
        return result;
    }

    const QString filter =
        "month = " + QString::number(month) +
        " AND year = " + QString::number(year);

    const QString answer = selectFromServerDB("schedule", "day, month, year, schedule", filter);

    const QJsonDocument document = parseServerJson(answer, errorMessage);

    if (!errorMessage.isEmpty()) {
        qDebug() << errorMessage;
        return result;
    }

    if (!document.isArray()) {
        errorMessage = "Сервер вернул расписание не в виде массива.";
        qDebug() << errorMessage;
        return result;
    }

    const QJsonArray rows = document.array();

    for (const QJsonValue& rowValue : rows) {
        appendServerScheduleRow(rowValue, month, year, result);
    }

    std::sort(result.begin(), result.end(), [](const QVector<ScheduleItem>& left, const QVector<ScheduleItem>& right) {
        if (left.isEmpty() || right.isEmpty()) {
            return left.size() < right.size();
        }
        return left.first().date < right.first().date;
        });

    return result;
}



bool getIsServerStart(int wait) {
    QTcpSocket socket;
    socket.connectToHost("127.0.0.1", 2000);

    if (socket.waitForConnected(wait)) { // Ждем подключения 3 секунды
        socket.disconnectFromHost();
        return 1;
    }

    return 0;
}

bool startServer(int wait) {

    QString scriptPath = QCoreApplication::applicationDirPath() + "/server_with_recognition.py";

    if (!QFile::exists(scriptPath)) {
        scriptPath = "server_with_recognition.py";
    }

    if (!QFile::exists(scriptPath)) {
        qDebug() << "Error: server.py not find";
        return false;
    }

    // Проверяем наличие Python
    QProcess checkPython;
    checkPython.start("python", QStringList() << "--version");
    if (!checkPython.waitForFinished(1000)) {
        qDebug() << "Error: Python not found";
        return false;
    }

    // Правильный формат arguments
    QStringList arguments;
    arguments << "/c" << "start" /*<< "/min"*/ << "python" << scriptPath;

    // Запускаем сервер в отдельном окне через cmd
    if (!QProcess::startDetached("cmd", arguments)) {
        qDebug() << "Error: failed to start server";
        return false;
    }

    qDebug() << "____Server process started____";

    // Ждем запуска сервера
    QThread::sleep(3);

    return getIsServerStart(wait);
}

