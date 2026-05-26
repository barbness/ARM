// Network.cpp
#include "Network.h"

#include <algorithm>

#include <QApplication>
#include <QCoreApplication>
#include <QDebug>
#include <QEventLoop>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QMap>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QTcpSocket>
#include <QThread>
#include <QTime>
#include <QDateTime>
#include <QSet>
#include <QStringList>
#include <QVariant>
#include <QTimer>
#include <QUrl>
#include <QUrlQuery>

namespace {

// ВАЖНО: если сервер находится на другом компьютере, замени 127.0.0.1
// на IP компьютера логопеда/сервера, например: http://192.168.1.15:2000

// const QString SERVER_BASE_URL = "http://127.0.0.1:2000";
const QString SERVER_BASE_URL = "http://map-with-places.cloudpub.ru";

QUrl serverUrl(const QString& path)
{
    return QUrl(SERVER_BASE_URL + path);
}


QString jsonErrorAnswer(const QString& errorText)
{
    QJsonObject object;
    object["status"] = "error";
    object["error"] = errorText;
    return QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Compact));
}

int serverNetworkPort()
{
    const QUrl url(SERVER_BASE_URL);

    if (url.port() > 0) {
        return url.port();
    }

    if (url.scheme() == "http") {
        return 80;
    }

    if (url.scheme() == "https") {
        return 443;
    }

    return 2000;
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

QString sendServerGetRequest(const QUrl& url, int timeoutMs = 15000)
{
    QNetworkRequest request(url);
    QNetworkAccessManager manager;
    QNetworkReply* reply = manager.get(request);

    QEventLoop loop;
    QTimer timer;
    bool timedOut = false;

    timer.setSingleShot(true);

    QObject::connect(&timer, &QTimer::timeout, &loop, [&]() {
        timedOut = true;
        if (reply && !reply->isFinished()) {
            reply->abort();
        }
        loop.quit();
    });

    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);

    timer.start(timeoutMs);
    loop.exec();
    timer.stop();

    if (timedOut) {
        const QString shortUrl = url.toDisplayString(QUrl::RemoveQuery);
        const QString error = "Сервер не ответил за " + QString::number(timeoutMs) +
                              " мс. Проверь, что сервер запущен и доступен: " + shortUrl +
                              ". Если ошибка появляется при загрузке домашнего задания, запрос был слишком тяжелым или серверная БД отвечает слишком долго.";
        reply->deleteLater();
        return jsonErrorAnswer(error);
    }

    if (reply->error() != QNetworkReply::NoError) {
        const QString shortUrl = url.toDisplayString(QUrl::RemoveQuery);
        const QString error = makeFriendlyServerError(reply->errorString()) +
                              ". URL запроса: " + shortUrl;
        reply->deleteLater();
        return jsonErrorAnswer(error);
    }

    const QString result = QString::fromUtf8(reply->readAll());
    reply->deleteLater();

    if (result.trimmed().isEmpty()) {
        return jsonErrorAnswer("Сервер вернул пустой ответ. URL запроса: " + url.toDisplayString(QUrl::RemoveQuery));
    }

    return result;
}

QString sqlString(QString value)
{
    value.replace("'", "''");
    return "'" + value + "'";
}

QString normalizeTime(const QString& time)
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
        return QString();
    }

    return parsedTime.toString("HH:mm");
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

QJsonArray scheduleJsonToArray(const QString& scheduleJson)
{
    QJsonArray result;

    const QString trimmed = scheduleJson.trimmed();
    if (trimmed.isEmpty()) {
        return result;
    }

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(trimmed.toUtf8(), &parseError);

    if (parseError.error != QJsonParseError::NoError) {
        qDebug() << "Ошибка парсинга JSON расписания при записи:" << parseError.errorString();
        return result;
    }

    if (document.isArray()) {
        return document.array();
    }

    if (document.isObject()) {
        const QJsonObject object = document.object();

        if (object.value("schedule").isArray()) {
            return object.value("schedule").toArray();
        }

        if (object.value("time").isString()) {
            result.append(object);
            return result;
        }
    }

    return result;
}

QString scheduleDateFilter(const QDate& date)
{
    return "day = " + QString::number(date.day()) +
           " AND month = " + QString::number(date.month()) +
           " AND year = " + QString::number(date.year());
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

bool serverArrayIsNotEmpty(const QString& answer)
{
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(answer.toUtf8(), &parseError);

    if (parseError.error != QJsonParseError::NoError || !document.isArray()) {
        return false;
    }

    return !document.array().isEmpty();
}


// Универсальное преобразование QJsonValue в QString.
// Сервер может вернуть строки, числа или bool, поэтому здесь приводим всё к тексту.
QString jsonValueToString(const QJsonValue& value)
{
    if (value.isString()) {
        return value.toString();
    }

    if (value.isDouble()) {
        return QString::number(value.toDouble(), 'g', 15);
    }

    if (value.isBool()) {
        return value.toBool() ? "1" : "0";
    }

    if (value.isNull() || value.isUndefined()) {
        return QString();
    }

    return value.toVariant().toString();
}

// Серверные SELECT-запросы в разных версиях server.py могут возвращать либо массивы:
// [ [1, "тип"], [2, "тип"] ], либо объекты: [ {"id":1, "homework_type":"тип"} ].
// Эта функция поддерживает оба варианта, чтобы клиент не падал из-за формата ответа.
QString rowString(const QJsonValue& rowValue, int index, const QString& key)
{
    if (rowValue.isArray()) {
        const QJsonArray row = rowValue.toArray();

        if (index >= 0 && index < row.size()) {
            return jsonValueToString(row.at(index));
        }

        return QString();
    }

    if (rowValue.isObject()) {
        const QJsonObject row = rowValue.toObject();
        return jsonValueToString(row.value(key));
    }

    return QString();
}

int rowInt(const QJsonValue& rowValue, int index, const QString& key, int defaultValue = -1)
{
    bool ok = false;
    const int value = rowString(rowValue, index, key).toInt(&ok);
    return ok ? value : defaultValue;
}

double rowDouble(const QJsonValue& rowValue, int index, const QString& key, double defaultValue = 0.0)
{
    bool ok = false;
    const double value = rowString(rowValue, index, key).toDouble(&ok);
    return ok ? value : defaultValue;
}

QDateTime scheduleDateTime(const ScheduleItem& item)
{
    const QString normalized = normalizeTime(item.time);

    QTime time = QTime::fromString(normalized, "HH:mm");

    if (!time.isValid()) {
        time = QTime(0, 0);
    }

    return QDateTime(item.date, time);
}

struct HomeworkAttemptServerRow {
    int imageId = -1;
    QString result;
    double score = 0.0;
    QString createdAt;
};

struct HomeworkImageMeta {
    QString type;
    QString subtype;
};


QString serverErrorFromAnswer(const QString& answer, const QString& fallbackMessage)
{
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(answer.toUtf8(), &parseError);

    if (parseError.error != QJsonParseError::NoError) {
        return fallbackMessage + " Ответ сервера: " + answer;
    }

    if (document.isObject()) {
        const QJsonObject object = document.object();
        if (object.value("status").toString() == "error") {
            return makeFriendlyServerError(object.value("error").toString(fallbackMessage));
        }
    }

    return QString();
}

bool serverCommandSucceeded(const QString& answer, QString& errorMessage, const QString& fallbackMessage)
{
    const QString parsedError = serverErrorFromAnswer(answer, fallbackMessage);

    if (!parsedError.isEmpty()) {
        errorMessage = parsedError;
        return false;
    }

    return true;
}

QStringList userFormInsertColumns()
{
    return {
        "user_id",
        "child_full_name",
        "child_birth_date",
        "child_weight",
        "child_height",
        "parent_full_name",
        "reason",
        "family_anamnesis",
        "what_pregnansy",
        "sick_while_pregnansy",
        "displacement_of_the_cervical_vertebrae",
        "diagnosis_after_birth",
        "agpar",
        "quality_sleep_appetite",
        "covid",
        "age_of_sosaniya",
        "somatic_illnesses",
        "brain_injuries",
        "poperhivaniya",
        "crawling",
        "spec_massage",
        "age_of_sitting",
        "age_of_walking",
        "brightness_of_syllables",
        "age_of_babbling",
        "age_of_phrase",
        "vaccinations",
        "malaise_and_cramps",
        "words_syllables_for_now",
        "asks",
        "main_hand",
        "new_places_behaviour",
        "family_talking",
        "peculiarities",
        "specialists",
        "technologies",
        "bicycle_riding",
        "roller_coaster",
        "fav_games",
        "play_alone_or_in_company",
        "jumping",
        "problem_with_dressing",
        "self_service",
        "food_chosing",
        "how_sleeps",
        "instinct_of_self_preservation"
    };
}

QStringList userFormInsertValues(int userId, const UserFormData& formData)
{
    return {
        QString::number(userId),
        sqlString(formData.childFullName),
        sqlString(formData.childBirthDate),
        sqlString(formData.childWeight),
        sqlString(formData.childHeight),
        sqlString(formData.parentFullName),
        sqlString(formData.reason),
        sqlString(formData.familyAnamnesis),
        sqlString(formData.whatPregnancy),
        sqlString(formData.sickWhilePregnancy),
        sqlString(formData.displacementOfTheCervicalVertebrae),
        sqlString(formData.diagnosisAfterBirth),
        QString::number(formData.agpar),
        sqlString(formData.qualitySleepAppetite),
        sqlString(formData.covid),
        sqlString(formData.ageOfSosaniya),
        sqlString(formData.somaticIllnesses),
        sqlString(formData.brainInjuries),
        sqlString(formData.poperhivaniya),
        sqlString(formData.crawling),
        sqlString(formData.specMassage),
        sqlString(formData.ageOfSitting),
        sqlString(formData.ageOfWalking),
        sqlString(formData.brightnessOfSyllables),
        sqlString(formData.ageOfBabbling),
        sqlString(formData.ageOfPhrase),
        sqlString(formData.vaccinations),
        sqlString(formData.malaiseAndCramps),
        sqlString(formData.wordsSyllablesForNow),
        sqlString(formData.asks),
        sqlString(formData.mainHand),
        sqlString(formData.newPlacesBehaviour),
        sqlString(formData.familyTalking),
        sqlString(formData.peculiarities),
        sqlString(formData.specialists),
        sqlString(formData.technologies),
        sqlString(formData.bicycleRiding),
        sqlString(formData.rollerCoaster),
        sqlString(formData.favGames),
        sqlString(formData.playAloneOrInCompany),
        sqlString(formData.jumping),
        sqlString(formData.problemWithDressing),
        sqlString(formData.selfService),
        sqlString(formData.foodChoosing),
        sqlString(formData.howSleeps),
        sqlString(formData.instinctOfSelfPreservation)
    };
}

bool findUserOnServer(const QString& login, int& userId, QString& passwordHash, QString& errorMessage)
{
    userId = -1;
    passwordHash.clear();

    const QString answer = selectFromServerDB(
        "users",
        "id, password_hash",
        "login = " + sqlString(login)
        );

    const QJsonDocument document = parseServerJson(answer, errorMessage);

    if (!errorMessage.isEmpty()) {
        return false;
    }

    if (!document.isArray() || document.array().isEmpty()) {
        return true;
    }

    userId = rowInt(document.array().first(), 0, "id", -1);
    passwordHash = rowString(document.array().first(), 1, "password_hash");

    if (userId < 0) {
        errorMessage = "Сервер вернул некорректный id пользователя.";
        return false;
    }

    return true;
}

bool serverUserHasForm(int userId, QString& errorMessage)
{
    const QString answer = selectFromServerDB(
        "user_forms",
        "id",
        "user_id = " + QString::number(userId) + " LIMIT 1"
        );

    const QJsonDocument document = parseServerJson(answer, errorMessage);

    if (!errorMessage.isEmpty()) {
        return true;
    }

    return document.isArray() && !document.array().isEmpty();
}

bool insertMultipleAnswersToServer(int formId, const QString& questionKey, const QStringList& answers, QString& errorMessage)
{
    for (const QString& answerText : answers) {
        if (answerText.trimmed().isEmpty()) {
            continue;
        }

        const QString values =
            QString::number(formId) + ", " +
            sqlString(questionKey) + ", " +
            sqlString(answerText.trimmed());

        const QString insertAnswer = insertIntoServerDB(
            "form_multiple_answers",
            "form_id, question_key, answer_text",
            values
            );

        if (!serverCommandSucceeded(insertAnswer, errorMessage, "Ошибка сохранения варианта ответа на сервере.")) {
            return false;
        }
    }

    return true;
}

} // namespace

QJsonObject serverAnswerParser(QString jsonString)
{
    if (jsonString == "[]") {
        return QJsonObject();
    }

    QJsonParseError parseError;
    QJsonDocument doc = QJsonDocument::fromJson(jsonString.toUtf8(), &parseError);

    if (parseError.error != QJsonParseError::NoError) {
        QJsonObject error;
        error["status"] = "error";
        error["error"] = jsonString + "\n" + parseError.errorString();
        error["error_type"] = "func error";
        return error;
    }

    if (!doc.isObject()) {
        QJsonObject error;
        error["status"] = "error";
        error["error"] = jsonString + "\nmain element not object";
        error["error_type"] = "func error";
        return error;
    }

    return doc.object();
}

QJsonArray strToArrJsonVal(QString jsonString)
{
    if (jsonString == "[]") {
        return QJsonArray();
    }

    QJsonParseError parseError;
    QJsonDocument doc = QJsonDocument::fromJson(jsonString.toUtf8(), &parseError);

    if (parseError.error != QJsonParseError::NoError) {
        qDebug() << jsonString << "Ошибка парсинга JSON:" << parseError.errorString();
        return QJsonArray();
    }

    if (!doc.isArray()) {
        qDebug() << doc << "main element not array";
        return QJsonArray();
    }

    return doc.array();
}

QString selectFromServerDB(QString tableName, QString selectParam, QString filter)
{
    QUrl url = serverUrl("/get_data");
    QUrlQuery query;
    query.addQueryItem("table", tableName);
    query.addQueryItem("selectParam", selectParam);
    query.addQueryItem("filter", filter);
    url.setQuery(query);

    return sendServerGetRequest(url);
}

QString insertIntoServerDB(QString tableName, QString insertparam, QString values)
{
    QUrl url = serverUrl("/post_data");
    QUrlQuery query;
    query.addQueryItem("table", tableName);
    query.addQueryItem("insertparam", insertparam);
    query.addQueryItem("values", values);
    url.setQuery(query);

    return sendServerGetRequest(url);
}

QString deleteFromServerDB(QString tableName, QString filter)
{
    QUrl url = serverUrl("/delete_data");
    QUrlQuery query;
    query.addQueryItem("table", tableName);
    query.addQueryItem("filter", filter);
    url.setQuery(query);

    return sendServerGetRequest(url);
}

QString updateFromServerDB(QString tableName, QString setParam, QString filter)
{
    QUrl url = serverUrl("/update_data");
    QUrlQuery query;
    query.addQueryItem("table", tableName);
    query.addQueryItem("setParam", setParam);
    query.addQueryItem("filter", filter);
    url.setQuery(query);

    return sendServerGetRequest(url);
}

bool getIsServerStart(int wait)
{
    QTcpSocket socket;
    const QUrl url(SERVER_BASE_URL);

    // Важно: если SERVER_BASE_URL = "http://example.com" без ":2000",
    // сетевые запросы QNetworkAccessManager идут на 80 порт.
    // Раньше проверка всегда пыталась подключиться к 2000 порту,
    // из-за этого приложение могло считать рабочий сервер недоступным.
    socket.connectToHost(url.host(), serverNetworkPort());

    if (socket.waitForConnected(wait)) {
        socket.disconnectFromHost();
        return true;
    }

    return false;
}

bool startServer(int wait)
{
    QString scriptPath = QCoreApplication::applicationDirPath() + "/server.py";

    if (!QFile::exists(scriptPath)) {
        scriptPath = "server.py";
    }

    if (!QFile::exists(scriptPath)) {
        qDebug() << "Error: server.py not find";
        return false;
    }

    QProcess checkPython;
    checkPython.start("python", QStringList() << "--version");

    if (!checkPython.waitForFinished(1000)) {
        qDebug() << "Error: Python not found";
        return false;
    }

    QStringList arguments;
    arguments << "/c" << "start" << "python" << scriptPath;

    if (!QProcess::startDetached("cmd", arguments)) {
        qDebug() << "Error: failed to start server";
        return false;
    }

    qDebug() << "____Server process started____";
    QThread::sleep(3);

    return getIsServerStart(wait);
}


bool sendCompletedRegistrationToServer(
    const QString& login,
    const QString& passwordHash,
    const UserFormData& formData,
    QString& errorMessage
    ) {
    errorMessage.clear();

    const QString cleanLogin = login.trimmed();
    const QString cleanPasswordHash = passwordHash.trimmed();

    if (cleanLogin.isEmpty()) {
        errorMessage = "Логин пользователя пустой.";
        return false;
    }

    if (cleanPasswordHash.isEmpty()) {
        errorMessage = "Hash пароля пустой.";
        return false;
    }

    int serverUserId = -1;
    QString serverPasswordHash;

    if (!findUserOnServer(cleanLogin, serverUserId, serverPasswordHash, errorMessage)) {
        return false;
    }

    if (serverUserId >= 0) {
        if (serverPasswordHash != cleanPasswordHash) {
            errorMessage = "На сервере уже есть пользователь с таким логином.";
            return false;
        }

        if (serverUserHasForm(serverUserId, errorMessage)) {
            if (!errorMessage.isEmpty()) {
                return false;
            }

            // Анкета уже есть на сервере.
            // Это не ошибка, потому что локальная анкета уже сохранена,
            // а сервер просто не требует повторной отправки.
            return true;
        }
    }
    else {
        const QString insertUserAnswer = insertIntoServerDB(
            "users",
            "login, password_hash",
            sqlString(cleanLogin) + ", " + sqlString(cleanPasswordHash)
            );

        if (!serverCommandSucceeded(insertUserAnswer, errorMessage, "Ошибка регистрации пользователя на сервере.")) {
            return false;
        }

        if (!findUserOnServer(cleanLogin, serverUserId, serverPasswordHash, errorMessage)) {
            return false;
        }

        if (serverUserId < 0) {
            errorMessage = "Пользователь был отправлен на сервер, но сервер не вернул его id.";
            return false;
        }
    }

    const QString insertFormAnswer = insertIntoServerDB(
        "user_forms",
        userFormInsertColumns().join(", "),
        userFormInsertValues(serverUserId, formData).join(", ")
        );

    if (!serverCommandSucceeded(insertFormAnswer, errorMessage, "Ошибка сохранения анкеты на сервере.")) {
        return false;
    }

    const QString formIdAnswer = selectFromServerDB(
        "user_forms",
        "id",
        "user_id = " + QString::number(serverUserId) + " ORDER BY id DESC LIMIT 1"
        );

    const QJsonDocument formIdDocument = parseServerJson(formIdAnswer, errorMessage);

    if (!errorMessage.isEmpty()) {
        return false;
    }

    if (!formIdDocument.isArray() || formIdDocument.array().isEmpty()) {
        errorMessage = "Анкета сохранена на сервере, но не удалось получить ее id.";
        return false;
    }

    const int serverFormId = rowInt(formIdDocument.array().first(), 0, "id", -1);

    if (serverFormId < 0) {
        errorMessage = "Сервер вернул некорректный id анкеты.";
        return false;
    }

    if (!insertMultipleAnswersToServer(serverFormId, "birth_features", formData.birthFeatures, errorMessage)) {
        return false;
    }

    if (!insertMultipleAnswersToServer(serverFormId, "somatic_features", formData.somaticFeatures, errorMessage)) {
        return false;
    }

    if (!insertMultipleAnswersToServer(serverFormId, "attitude_of_family_members", formData.attitudeOfFamilyMembers, errorMessage)) {
        return false;
    }

    return true;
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

QVector<ScheduleItem> loadScheduleFromServer(const QDate& date, QString& errorMessage)
{
    QVector<ScheduleItem> result;

    if (!date.isValid()) {
        errorMessage = "Некорректная дата.";
        return result;
    }

    const QVector<QVector<ScheduleItem>> monthSchedule = loadMonthScheduleFromServer(date.month(), date.year(), errorMessage);

    if (!errorMessage.isEmpty()) {
        return result;
    }

    for (const QVector<ScheduleItem>& daySchedule : monthSchedule) {
        if (!daySchedule.isEmpty() && daySchedule.first().date == date) {
            result = daySchedule;
            break;
        }
    }

    std::sort(result.begin(), result.end(), [](const ScheduleItem& left, const ScheduleItem& right) {
        return left.time < right.time;
    });

    return result;
}

bool sendScheduleRequestToServer(const QString& login, const QDate& date, const QString& time, QString& errorMessage)
{
    // Пользователь сразу занимает свободное время в основной таблице schedule.
    const QString cleanLogin = login.trimmed();
    const QString normalizedTime = normalizeTime(time);

    if (cleanLogin.isEmpty()) {
        errorMessage = "Логин пользователя пустой.";
        return false;
    }

    if (!date.isValid()) {
        errorMessage = "Некорректная дата.";
        return false;
    }

    if (normalizedTime.isEmpty()) {
        errorMessage = "Некорректный формат времени.";
        return false;
    }

    const QString filter = scheduleDateFilter(date);

    // 1) Загружаем расписание конкретного дня и проверяем, что время еще свободно.
    const QString rowsAnswer = selectFromServerDB(
        "schedule",
        "day, month, year, schedule",
        filter
        );

    QString parseError;
    const QJsonDocument rowsDocument = parseServerJson(rowsAnswer, parseError);

    if (!parseError.isEmpty()) {
        errorMessage = parseError;
        return false;
    }

    if (!rowsDocument.isArray()) {
        errorMessage = "Сервер вернул расписание не в виде массива.";
        return false;
    }

    const QJsonArray rows = rowsDocument.array();
    QString scheduleJson;

    if (!rows.isEmpty()) {
        const QJsonValue firstRow = rows.first();
        scheduleJson = rowString(firstRow, 3, "schedule");

        const QVector<ScheduleItem> daySchedule = parseScheduleJson(scheduleJson, date);
        for (const ScheduleItem& item : daySchedule) {
            if (normalizeTime(item.time) == normalizedTime) {
                errorMessage = "Это время уже занято.";
                return false;
            }
        }
    }

    // 2) Добавляем пользователя прямо в JSON-расписание этого дня.
    QJsonArray scheduleArray = scheduleJsonToArray(scheduleJson);

    QJsonObject newSlot;
    newSlot["day"] = date.day();
    newSlot["time"] = normalizedTime;
    newSlot["user"] = cleanLogin;
    scheduleArray.append(newSlot);

    const QString updatedScheduleJson = QString::fromUtf8(
        QJsonDocument(scheduleArray).toJson(QJsonDocument::Compact)
        );

    if (rows.isEmpty()) {
        const QString insertParams = "day, month, year, schedule";
        const QString values =
            QString::number(date.day()) + ", " +
            QString::number(date.month()) + ", " +
            QString::number(date.year()) + ", " +
            sqlString(updatedScheduleJson);

        const QString insertAnswer = insertIntoServerDB("schedule", insertParams, values);
        return serverCommandSucceeded(insertAnswer, errorMessage, "Ошибка записи в расписание на сервере.");
    }

    const QString updateAnswer = updateFromServerDB(
        "schedule",
        "schedule = " + sqlString(updatedScheduleJson),
        filter
        );

    return serverCommandSucceeded(updateAnswer, errorMessage, "Ошибка обновления расписания на сервере.");
}

ScheduleItem loadNextLessonForUserFromServer(const QString& login, QString& errorMessage)
{
    ScheduleItem result;

    const QString cleanLogin = login.trimmed();

    if (cleanLogin.isEmpty()) {
        errorMessage = "Логин пользователя пустой.";
        return result;
    }

    const QDate today = QDate::currentDate();

    /*
     * ВАЖНО:
     * Раньше ближайшее занятие искалось через загрузку 12 месяцев подряд.
     * Из-за этого MainScreen мог зависать или получать timeout от /get_data.
     * Теперь делаем один SELECT: берем только строки schedule с сегодняшнего дня и дальше.
     *
     * По твоей логике сегодняшняя дата подходит, даже если время занятия уже меньше
     * текущего времени. Поэтому фильтр отсекает только даты раньше сегодняшней.
     */
    const QString filter =
        "(year > " + QString::number(today.year()) + ") OR "
        "(year = " + QString::number(today.year()) +
        " AND month > " + QString::number(today.month()) + ") OR "
        "(year = " + QString::number(today.year()) +
        " AND month = " + QString::number(today.month()) +
        " AND day >= " + QString::number(today.day()) + ")";

    const QString answer = selectFromServerDB(
        "schedule",
        "day, month, year, schedule",
        filter
        );

    const QJsonDocument document = parseServerJson(answer, errorMessage);

    if (!errorMessage.isEmpty()) {
        return result;
    }

    if (!document.isArray()) {
        errorMessage = "Сервер вернул расписание не в виде массива.";
        return result;
    }

    bool found = false;
    QDateTime bestDateTime;

    for (const QJsonValue& rowValue : document.array()) {
        const int rowDay = rowInt(rowValue, 0, "day", -1);
        const int rowMonth = rowInt(rowValue, 1, "month", -1);
        const int rowYear = rowInt(rowValue, 2, "year", -1);
        const QDate rowDate(rowYear, rowMonth, rowDay);

        if (!rowDate.isValid()) {
            continue;
        }

        // Отсекаем только предыдущие даты. Сегодняшнюю дату оставляем.
        if (rowDate < today) {
            continue;
        }

        QString scheduleJson = rowString(rowValue, 3, "schedule");

        // На случай, если сервер вернул schedule не строкой, а JSON-массивом/объектом.
        if (scheduleJson.trimmed().isEmpty()) {
            QJsonValue scheduleValue;

            if (rowValue.isArray()) {
                const QJsonArray row = rowValue.toArray();
                if (row.size() > 3) {
                    scheduleValue = row.at(3);
                }
            } else if (rowValue.isObject()) {
                scheduleValue = rowValue.toObject().value("schedule");
            }

            if (scheduleValue.isArray()) {
                scheduleJson = QString::fromUtf8(
                    QJsonDocument(scheduleValue.toArray()).toJson(QJsonDocument::Compact)
                    );
            } else if (scheduleValue.isObject()) {
                scheduleJson = QString::fromUtf8(
                    QJsonDocument(scheduleValue.toObject()).toJson(QJsonDocument::Compact)
                    );
            }
        }

        const QVector<ScheduleItem> daySchedule = parseScheduleJson(scheduleJson, rowDate);

        for (const ScheduleItem& item : daySchedule) {
            if (!item.date.isValid()) {
                continue;
            }

            if (item.date < today) {
                continue;
            }

            if (item.user.trimmed().compare(cleanLogin, Qt::CaseInsensitive) != 0) {
                continue;
            }

            const QDateTime itemDateTime = scheduleDateTime(item);

            if (!found || itemDateTime < bestDateTime) {
                found = true;
                bestDateTime = itemDateTime;
                result = item;
            }
        }
    }

    return result;
}

QList<HomeworkTypeProgress> loadUserHomeworkTypeProgressFromServer(
    const QString& login,
    QString& errorMessage
    ) {
    QList<HomeworkTypeProgress> result;

    const QString cleanLogin = login.trimmed();

    if (cleanLogin.isEmpty()) {
        errorMessage = "Логин пользователя пустой.";
        return result;
    }

    // 1) Сначала находим id пользователя на сервере.
    // Так мы не используем локальную таблицу users на компьютере пользователя.
    const QString userAnswer = selectFromServerDB(
        "users",
        "id",
        "login = " + sqlString(cleanLogin)
        );

    const QJsonDocument userDocument = parseServerJson(userAnswer, errorMessage);

    if (!errorMessage.isEmpty()) {
        return result;
    }

    if (!userDocument.isArray() || userDocument.array().isEmpty()) {
        errorMessage = "Пользователь не найден на сервере.";
        return result;
    }

    const int userId = rowInt(userDocument.array().first(), 0, "id", -1);

    if (userId < 0) {
        errorMessage = "Сервер вернул некорректный id пользователя.";
        return result;
    }

    // 2) Загружаем все попытки пользователя с сервера.
    // Это главная таблица для прогресса на MainScreen.
    const QString attemptsAnswer = selectFromServerDB(
        "homework_attempts",
        "image_id, result, score, created_at",
        "user_id = " + QString::number(userId)
        );

    const QJsonDocument attemptsDocument = parseServerJson(attemptsAnswer, errorMessage);

    if (!errorMessage.isEmpty()) {
        return result;
    }

    if (!attemptsDocument.isArray()) {
        errorMessage = "Сервер вернул попытки домашнего задания не в виде массива.";
        return result;
    }

    QList<HomeworkAttemptServerRow> attempts;
    QSet<int> imageIds;

    for (const QJsonValue& rowValue : attemptsDocument.array()) {
        HomeworkAttemptServerRow attempt;
        attempt.imageId = rowInt(rowValue, 0, "image_id", -1);
        attempt.result = rowString(rowValue, 1, "result");
        attempt.score = rowDouble(rowValue, 2, "score", 0.0);
        attempt.createdAt = rowString(rowValue, 3, "created_at");

        if (attempt.imageId < 0) {
            continue;
        }

        attempts.append(attempt);
        imageIds.insert(attempt.imageId);
    }

    if (attempts.isEmpty()) {
        return result;
    }

    // 3) Для каждой попытки нужно понять тип и подтип задания.
    // Они лежат на сервере в image_files, поэтому дополнительно загружаем метаданные картинок.
    QStringList imageIdList;
    for (int imageId : imageIds) {
        imageIdList.append(QString::number(imageId));
    }

    const QString imagesAnswer = selectFromServerDB(
        "image_files",
        "id, homework_type, homework_subtype",
        "id IN (" + imageIdList.join(", ") + ")"
        );

    const QJsonDocument imagesDocument = parseServerJson(imagesAnswer, errorMessage);

    if (!errorMessage.isEmpty()) {
        return result;
    }

    if (!imagesDocument.isArray()) {
        errorMessage = "Сервер вернул данные заданий не в виде массива.";
        return result;
    }

    QMap<int, HomeworkImageMeta> imageMetaById;

    for (const QJsonValue& rowValue : imagesDocument.array()) {
        const int imageId = rowInt(rowValue, 0, "id", -1);

        if (imageId < 0) {
            continue;
        }

        HomeworkImageMeta meta;
        meta.type = rowString(rowValue, 1, "homework_type").trimmed();
        meta.subtype = rowString(rowValue, 2, "homework_subtype").trimmed();

        if (meta.type.isEmpty()) {
            meta.type = "Без типа";
        }

        if (meta.subtype.isEmpty()) {
            meta.subtype = "Без подтипа";
        }

        imageMetaById[imageId] = meta;
    }

    // 4) Группируем попытки по типам заданий.
    // Именно этот список карточек отображается в MainScreen.
    QMap<QString, HomeworkTypeProgress> progressByType;

    HomeworkImageMeta defaultMeta;
    defaultMeta.type = "Без типа";
    defaultMeta.subtype = "Без подтипа";

    for (const HomeworkAttemptServerRow& attempt : attempts) {
        const HomeworkImageMeta meta = imageMetaById.value(attempt.imageId, defaultMeta);

        HomeworkTypeProgress progress = progressByType.value(meta.type);
        progress.homeworkType = meta.type;
        progress.attemptsCount++;

        if (progress.bestScore < 0.0 || attempt.score > progress.bestScore) {
            progress.bestScore = attempt.score;
            progress.bestSubtype = meta.subtype;
            progress.bestResult = attempt.result;
        }

        if (progress.worstScore < 0.0 || attempt.score < progress.worstScore) {
            progress.worstScore = attempt.score;
            progress.worstSubtype = meta.subtype;
            progress.worstResult = attempt.result;
        }

        if (attempt.createdAt > progress.lastAttemptDate) {
            progress.lastAttemptDate = attempt.createdAt;
        }

        progressByType[meta.type] = progress;
    }

    for (const HomeworkTypeProgress& item : progressByType) {
        result.append(item);
    }

    return result;
}

bool saveHomeworkAttemptToServer(
    const QString& login,
    int imageId,
    const QString& audioPath,
    const HomeworkCheckResult& result,
    QString& errorMessage
    ) {
    const QString cleanLogin = login.trimmed();

    if (cleanLogin.isEmpty()) {
        errorMessage = "Логин пользователя пустой.";
        return false;
    }

    if (imageId < 0) {
        errorMessage = "Некорректный id задания.";
        return false;
    }

    // На пользовательском компьютере может не быть общей таблицы users,
    // поэтому id пользователя ищем на сервере по login.
    const QString userAnswer = selectFromServerDB(
        "users",
        "id",
        "login = " + sqlString(cleanLogin)
        );

    const QJsonDocument userDocument = parseServerJson(userAnswer, errorMessage);

    if (!errorMessage.isEmpty()) {
        return false;
    }

    if (!userDocument.isArray() || userDocument.array().isEmpty()) {
        errorMessage = "Пользователь не найден на сервере.";
        return false;
    }

    const int userId = rowInt(userDocument.array().first(), 0, "id", -1);

    if (userId < 0) {
        errorMessage = "Сервер вернул некорректный id пользователя.";
        return false;
    }

    // Проверяем, что задание существует именно на сервере.
    // Это защищает от сохранения попытки с устаревшим/локальным imageId.
    const QString imageAnswer = selectFromServerDB(
        "image_files",
        "id",
        "id = " + QString::number(imageId)
        );

    const QJsonDocument imageDocument = parseServerJson(imageAnswer, errorMessage);

    if (!errorMessage.isEmpty()) {
        return false;
    }

    if (!imageDocument.isArray() || imageDocument.array().isEmpty()) {
        errorMessage = "Задание не найдено на сервере.";
        return false;
    }

    // Сохраняем попытку на сервер.
    // После этого MainScreen сможет увидеть новый прогресс при следующей загрузке.
    const QString insertParams =
        "user_id, "
        "image_id, "
        "audio_path, "
        "reference_text, "
        "recognized_text, "
        "result, "
        "score, "
        "audio_quality_status, "
        "audio_quality_message, "
        "feedback, "
        "server_json";

    const QString values =
        QString::number(userId) + ", " +
        QString::number(imageId) + ", " +
        sqlString(audioPath) + ", " +
        sqlString(result.referenceText) + ", " +
        sqlString(result.recognizedText) + ", " +
        sqlString(result.result) + ", " +
        QString::number(result.score, 'f', 6) + ", " +
        sqlString(result.audioQualityStatus) + ", " +
        sqlString(result.audioQualityMessage) + ", " +
        sqlString(result.feedback) + ", " +
        sqlString(result.rawJson);

    const QString insertAnswer =
        insertIntoServerDB("homework_attempts", insertParams, values);

    const QJsonObject object = serverAnswerParser(insertAnswer);

    if (object.value("status").toString() == "error") {
        errorMessage =
            object.value("error").toString("Ошибка сохранения попытки на сервере.");
        return false;
    }

    return true;
}

