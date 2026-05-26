#include "databasemanager.h"
#include "Network.h"
#include "audioqualityvalidator.h"

#include <QCryptographicHash>
#include <QDebug>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QMap>
#include <QMimeDatabase>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QSet>
#include <QStringList>
#include <QVariant>

namespace {
QMap<QString, QString> pendingPasswordHashes;

QString hashPassword(const QString& password)
{
    QByteArray data = password.toUtf8();

    for (int i = 0; i < 100000; ++i) {
        data = QCryptographicHash::hash(data, QCryptographicHash::Sha256);
    }

    return QString::fromLatin1(data.toHex());
}

QString sqlString(QString value)
{
    value.replace("'", "''");
    return "'" + value + "'";
}

QString sqlBase64(const QByteArray& data)
{
    return sqlString(QString::fromLatin1(data.toBase64()));
}


QString makeFriendlyServerError(const QString& errorText)
{
    if (errorText.contains("Driver not loaded", Qt::CaseInsensitive)) {
        return "Сервер не смог открыть базу данных: SQL-драйвер не загружен. "
               "Ошибка не в анкете, а в подключении серверной БД. "
               "Проверь server.py/серверную БД. Исходная ошибка: " + errorText;
    }

    if (errorText.contains("Connection refused", Qt::CaseInsensitive)) {
        return "Соединение отклонено: нужный сервер не запущен или указан неправильный IP/порт. "
               "Исходная ошибка: " + errorText;
    }

    return errorText;
}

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

    if (value.isArray()) {
        return QString::fromUtf8(QJsonDocument(value.toArray()).toJson(QJsonDocument::Compact));
    }

    if (value.isObject()) {
        return QString::fromUtf8(QJsonDocument(value.toObject()).toJson(QJsonDocument::Compact));
    }

    return value.toVariant().toString();
}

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
        return jsonValueToString(rowValue.toObject().value(key));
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

QByteArray rowImageData(const QJsonValue& rowValue, int index, const QString& key)
{
    const QString text = rowString(rowValue, index, key);

    if (text.isEmpty()) {
        return QByteArray();
    }

    const QByteArray decoded = QByteArray::fromBase64(text.toLatin1());

    // Если сервер вернул уже не base64, а обычные байты/строку, оставляем fallback.
    return decoded.isEmpty() ? text.toUtf8() : decoded;
}

QJsonDocument parseServerJson(const QString& answer, QString& errorMessage)
{
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(answer.toUtf8(), &parseError);

    if (parseError.error != QJsonParseError::NoError) {
        errorMessage = "Сервер вернул некорректный JSON: " + parseError.errorString()
                       + " Ответ сервера: " + answer;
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

bool selectRows(
    const QString& tableName,
    const QString& selectParam,
    const QString& filter,
    QJsonArray& rows,
    QString& errorMessage
    )
{
    rows = QJsonArray();

    const QString answer = selectFromServerDB(tableName, selectParam, filter);
    const QJsonDocument document = parseServerJson(answer, errorMessage);

    if (!errorMessage.isEmpty()) {
        return false;
    }

    if (!document.isArray()) {
        errorMessage = "Сервер вернул данные не в виде массива.";
        return false;
    }

    rows = document.array();
    return true;
}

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

bool findUserOnServer(const QString& login, int& userId, QString& passwordHash, QString& errorMessage)
{
    userId = -1;
    passwordHash.clear();

    QJsonArray rows;
    if (!selectRows(
            "users",
            "id, password_hash",
            "login = " + sqlString(login),
            rows,
            errorMessage
            )) {
        return false;
    }

    if (rows.isEmpty()) {
        return true;
    }

    userId = rowInt(rows.first(), 0, "id", -1);
    passwordHash = rowString(rows.first(), 1, "password_hash");

    if (userId < 0) {
        errorMessage = "Сервер вернул некорректный id пользователя.";
        return false;
    }

    return true;
}

int getUserIdByLoginFromServer(const QString& login, QString& errorMessage)
{
    int userId = -1;
    QString passwordHash;

    if (!findUserOnServer(login.trimmed(), userId, passwordHash, errorMessage)) {
        return -1;
    }

    if (userId < 0) {
        errorMessage = "Пользователь не найден на сервере.";
        return -1;
    }

    return userId;
}

bool serverUserHasForm(int userId, QString& errorMessage)
{
    QJsonArray rows;
    if (!selectRows(
            "user_forms",
            "id",
            "user_id = " + QString::number(userId) + " LIMIT 1",
            rows,
            errorMessage
            )) {
        return false;
    }

    return !rows.isEmpty();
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

bool insertMultipleAnswersToServer(
    int formId,
    const QString& questionKey,
    const QStringList& answers,
    QString& errorMessage
    )
{
    for (const QString& rawAnswer : answers) {
        const QString answerText = rawAnswer.trimmed();

        if (answerText.isEmpty()) {
            continue;
        }

        const QString answer = insertIntoServerDB(
            "form_multiple_answers",
            "form_id, question_key, answer_text",
            QString::number(formId) + ", " + sqlString(questionKey) + ", " + sqlString(answerText)
            );

        if (!serverCommandSucceeded(answer, errorMessage, "Ошибка сохранения варианта ответа на сервере.")) {
            return false;
        }
    }

    return true;
}

bool insertUserFormToServer(int userId, const UserFormData& formData, QString& errorMessage)
{
    const QString insertAnswer = insertIntoServerDB(
        "user_forms",
        userFormInsertColumns().join(", "),
        userFormInsertValues(userId, formData).join(", ")
        );

    if (!serverCommandSucceeded(insertAnswer, errorMessage, "Ошибка сохранения анкеты на сервере.")) {
        return false;
    }

    QJsonArray formRows;
    if (!selectRows(
            "user_forms",
            "id",
            "user_id = " + QString::number(userId) + " ORDER BY id DESC LIMIT 1",
            formRows,
            errorMessage
            )) {
        return false;
    }

    if (formRows.isEmpty()) {
        errorMessage = "Анкета сохранена на сервере, но не удалось получить ее id.";
        return false;
    }

    const int formId = rowInt(formRows.first(), 0, "id", -1);

    if (formId < 0) {
        errorMessage = "Сервер вернул некорректный id анкеты.";
        return false;
    }

    if (!insertMultipleAnswersToServer(formId, "birth_features", formData.birthFeatures, errorMessage)) {
        return false;
    }

    if (!insertMultipleAnswersToServer(formId, "somatic_features", formData.somaticFeatures, errorMessage)) {
        return false;
    }

    if (!insertMultipleAnswersToServer(formId, "attitude_of_family_members", formData.attitudeOfFamilyMembers, errorMessage)) {
        return false;
    }

    return true;
}

HomeworkImageData homeworkImageFromRow(const QJsonValue& rowValue)
{
    HomeworkImageData item;

    item.id = rowInt(rowValue, 0, "id", -1);
    item.fileName = rowString(rowValue, 1, "file_name");
    item.mimeType = rowString(rowValue, 2, "mime_type");
    item.imageData = rowImageData(rowValue, 3, "image_data");
    item.homeworkType = rowString(rowValue, 4, "homework_type").trimmed();
    item.homeworkSubtype = rowString(rowValue, 5, "homework_subtype").trimmed();
    item.referenceText = rowString(rowValue, 6, "reference_text");
    item.targetSound = rowString(rowValue, 7, "target_sound");
    item.instructionText = rowString(rowValue, 8, "instruction_text");

    if (item.homeworkType.isEmpty()) {
        item.homeworkType = "Без типа";
    }

    if (item.homeworkSubtype.isEmpty()) {
        item.homeworkSubtype = "Без подтипа";
    }

    return item;
}

QString homeworkImageSelectFields()
{
    return "id, "
           "file_name, "
           "mime_type, "
           "image_data, "
           "COALESCE(NULLIF(homework_type, ''), 'Без типа') AS homework_type, "
           "COALESCE(NULLIF(homework_subtype, ''), 'Без подтипа') AS homework_subtype, "
           "COALESCE(reference_text, '') AS reference_text, "
           "COALESCE(target_sound, '') AS target_sound, "
           "COALESCE(instruction_text, '') AS instruction_text";
}

QString joinedHomeworkImageSelectFields()
{
    return "image_files.id AS id, "
           "image_files.file_name AS file_name, "
           "image_files.mime_type AS mime_type, "
           "image_files.image_data AS image_data, "
           "COALESCE(NULLIF(image_files.homework_type, ''), 'Без типа') AS homework_type, "
           "COALESCE(NULLIF(image_files.homework_subtype, ''), 'Без подтипа') AS homework_subtype, "
           "COALESCE(image_files.reference_text, '') AS reference_text, "
           "COALESCE(image_files.target_sound, '') AS target_sound, "
           "COALESCE(image_files.instruction_text, '') AS instruction_text";
}

QString userFormsSelectFields()
{
    return "child_full_name, "
           "child_birth_date, "
           "child_weight, "
           "child_height, "
           "parent_full_name, "
           "reason, "
           "family_anamnesis, "
           "what_pregnansy, "
           "sick_while_pregnansy, "
           "displacement_of_the_cervical_vertebrae, "
           "diagnosis_after_birth, "
           "agpar, "
           "quality_sleep_appetite, "
           "covid, "
           "age_of_sosaniya, "
           "somatic_illnesses, "
           "brain_injuries, "
           "poperhivaniya, "
           "crawling, "
           "spec_massage, "
           "age_of_sitting, "
           "age_of_walking, "
           "brightness_of_syllables, "
           "age_of_babbling, "
           "age_of_phrase, "
           "vaccinations, "
           "malaise_and_cramps, "
           "words_syllables_for_now, "
           "asks, "
           "main_hand, "
           "new_places_behaviour, "
           "family_talking, "
           "peculiarities, "
           "specialists, "
           "technologies, "
           "bicycle_riding, "
           "roller_coaster, "
           "fav_games, "
           "play_alone_or_in_company, "
           "jumping, "
           "problem_with_dressing, "
           "self_service, "
           "food_chosing, "
           "how_sleeps, "
           "instinct_of_self_preservation";
}

QStringList loadMultipleAnswers(int formId, const QString& questionKey)
{
    QString errorMessage;
    QJsonArray rows;
    QStringList answers;

    if (!selectRows(
            "form_multiple_answers",
            "answer_text",
            "form_id = " + QString::number(formId)
                + " AND question_key = " + sqlString(questionKey)
                + " ORDER BY id",
            rows,
            errorMessage
            )) {
        qDebug() << errorMessage;
        return answers;
    }

    for (const QJsonValue& rowValue : rows) {
        answers.append(rowString(rowValue, 0, "answer_text"));
    }

    return answers;
}

bool execLocalCreate(const QString& sql, const QString& tableName, QString& errorMessage)
{
    QSqlQuery query;

    if (!query.exec(sql)) {
        errorMessage = "Ошибка создания локальной таблицы " + tableName + ": " + query.lastError().text();
        return false;
    }

    return true;
}

bool ensureLocalDatabase(QString& errorMessage)
{
    errorMessage.clear();

    QSqlDatabase db;

    if (QSqlDatabase::contains("qt_sql_default_connection")) {
        db = QSqlDatabase::database("qt_sql_default_connection");
    } else {
        db = QSqlDatabase::addDatabase("QSQLITE");
        db.setDatabaseName("database.db");
    }

    if (!db.isOpen() && !db.open()) {
        errorMessage = "Не удалось открыть локальную базу данных: " + db.lastError().text();
        return false;
    }

    if (!execLocalCreate(
            "CREATE TABLE IF NOT EXISTS users ("
            "id INTEGER PRIMARY KEY AUTOINCREMENT, "
            "login TEXT UNIQUE NOT NULL, "
            "password_hash TEXT NOT NULL"
            ")",
            "users",
            errorMessage
            )) {
        return false;
    }

    if (!execLocalCreate(
            "CREATE TABLE IF NOT EXISTS user_forms ("
            "id INTEGER PRIMARY KEY AUTOINCREMENT, "
            "user_id INTEGER NOT NULL, "
            "child_full_name TEXT, "
            "child_birth_date TEXT, "
            "child_weight TEXT, "
            "child_height TEXT, "
            "parent_full_name TEXT, "
            "reason TEXT, "
            "family_anamnesis TEXT, "
            "what_pregnansy TEXT, "
            "sick_while_pregnansy TEXT, "
            "displacement_of_the_cervical_vertebrae TEXT, "
            "diagnosis_after_birth TEXT, "
            "agpar INTEGER, "
            "quality_sleep_appetite TEXT, "
            "covid TEXT, "
            "age_of_sosaniya TEXT, "
            "somatic_illnesses TEXT, "
            "brain_injuries TEXT, "
            "poperhivaniya TEXT, "
            "crawling TEXT, "
            "spec_massage TEXT, "
            "age_of_sitting TEXT, "
            "age_of_walking TEXT, "
            "brightness_of_syllables TEXT, "
            "age_of_babbling TEXT, "
            "age_of_phrase TEXT, "
            "vaccinations TEXT, "
            "malaise_and_cramps TEXT, "
            "words_syllables_for_now TEXT, "
            "asks TEXT, "
            "main_hand TEXT, "
            "new_places_behaviour TEXT, "
            "family_talking TEXT, "
            "peculiarities TEXT, "
            "specialists TEXT, "
            "technologies TEXT, "
            "bicycle_riding TEXT, "
            "roller_coaster TEXT, "
            "fav_games TEXT, "
            "play_alone_or_in_company TEXT, "
            "jumping TEXT, "
            "problem_with_dressing TEXT, "
            "self_service TEXT, "
            "food_chosing TEXT, "
            "how_sleeps TEXT, "
            "instinct_of_self_preservation TEXT, "
            "created_at TEXT DEFAULT CURRENT_TIMESTAMP, "
            "FOREIGN KEY(user_id) REFERENCES users(id)"
            ")",
            "user_forms",
            errorMessage
            )) {
        return false;
    }

    if (!execLocalCreate(
            "CREATE TABLE IF NOT EXISTS form_multiple_answers ("
            "id INTEGER PRIMARY KEY AUTOINCREMENT, "
            "form_id INTEGER NOT NULL, "
            "question_key TEXT NOT NULL, "
            "answer_text TEXT NOT NULL, "
            "FOREIGN KEY(form_id) REFERENCES user_forms(id)"
            ")",
            "form_multiple_answers",
            errorMessage
            )) {
        return false;
    }

    return true;
}

int findLocalUser(const QString& login, QString* passwordHash, QString& errorMessage)
{
    if (!ensureLocalDatabase(errorMessage)) {
        return -2;
    }

    QSqlQuery query;
    query.prepare("SELECT id, password_hash FROM users WHERE login = :login");
    query.bindValue(":login", login.trimmed());

    if (!query.exec()) {
        errorMessage = "Ошибка проверки локального пользователя: " + query.lastError().text();
        return -2;
    }

    if (!query.next()) {
        return -1;
    }

    if (passwordHash) {
        *passwordHash = query.value(1).toString();
    }

    return query.value(0).toInt();
}

bool insertMultipleAnswersLocally(
    int formId,
    const QString& questionKey,
    const QStringList& answers,
    QString& errorMessage
    )
{
    for (const QString& rawAnswer : answers) {
        const QString answer = rawAnswer.trimmed();

        if (answer.isEmpty()) {
            continue;
        }

        QSqlQuery query;
        query.prepare(
            "INSERT INTO form_multiple_answers (form_id, question_key, answer_text) "
            "VALUES (:form_id, :question_key, :answer_text)"
            );
        query.bindValue(":form_id", formId);
        query.bindValue(":question_key", questionKey);
        query.bindValue(":answer_text", answer);

        if (!query.exec()) {
            errorMessage = "Ошибка локального сохранения множественного ответа: " + query.lastError().text();
            return false;
        }
    }

    return true;
}

bool saveUserFormLocally(
    const QString& login,
    const QString& passwordHash,
    const UserFormData& formData,
    QString& errorMessage
    )
{
    if (!ensureLocalDatabase(errorMessage)) {
        return false;
    }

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

    QSqlDatabase db = QSqlDatabase::database("qt_sql_default_connection");

    if (!db.transaction()) {
        errorMessage = "Не удалось начать локальную транзакцию: " + db.lastError().text();
        return false;
    }

    int userId = -1;
    QString existingHash;

    {
        QSqlQuery query;
        query.prepare("SELECT id, password_hash FROM users WHERE login = :login");
        query.bindValue(":login", cleanLogin);

        if (!query.exec()) {
            errorMessage = "Ошибка проверки локального пользователя: " + query.lastError().text();
            db.rollback();
            return false;
        }

        if (query.next()) {
            userId = query.value(0).toInt();
            existingHash = query.value(1).toString();
        }
    }

    if (userId >= 0) {
        if (!existingHash.isEmpty() && existingHash != cleanPasswordHash) {
            errorMessage = "В локальной базе уже есть пользователь с таким логином.";
            db.rollback();
            return false;
        }
    } else {
        QSqlQuery query;
        query.prepare("INSERT INTO users (login, password_hash) VALUES (:login, :password_hash)");
        query.bindValue(":login", cleanLogin);
        query.bindValue(":password_hash", cleanPasswordHash);

        if (!query.exec()) {
            errorMessage = "Ошибка локального сохранения пользователя: " + query.lastError().text();
            db.rollback();
            return false;
        }

        bool ok = false;
        userId = query.lastInsertId().toInt(&ok);

        if (!ok || userId <= 0) {
            errorMessage = "Пользователь сохранен локально, но не удалось получить его id.";
            db.rollback();
            return false;
        }
    }

    QSqlQuery formQuery;
    formQuery.prepare(
        "INSERT INTO user_forms ("
        "user_id, "
        "child_full_name, "
        "child_birth_date, "
        "child_weight, "
        "child_height, "
        "parent_full_name, "
        "reason, "
        "family_anamnesis, "
        "what_pregnansy, "
        "sick_while_pregnansy, "
        "displacement_of_the_cervical_vertebrae, "
        "diagnosis_after_birth, "
        "agpar, "
        "quality_sleep_appetite, "
        "covid, "
        "age_of_sosaniya, "
        "somatic_illnesses, "
        "brain_injuries, "
        "poperhivaniya, "
        "crawling, "
        "spec_massage, "
        "age_of_sitting, "
        "age_of_walking, "
        "brightness_of_syllables, "
        "age_of_babbling, "
        "age_of_phrase, "
        "vaccinations, "
        "malaise_and_cramps, "
        "words_syllables_for_now, "
        "asks, "
        "main_hand, "
        "new_places_behaviour, "
        "family_talking, "
        "peculiarities, "
        "specialists, "
        "technologies, "
        "bicycle_riding, "
        "roller_coaster, "
        "fav_games, "
        "play_alone_or_in_company, "
        "jumping, "
        "problem_with_dressing, "
        "self_service, "
        "food_chosing, "
        "how_sleeps, "
        "instinct_of_self_preservation"
        ") VALUES ("
        ":user_id, "
        ":child_full_name, "
        ":child_birth_date, "
        ":child_weight, "
        ":child_height, "
        ":parent_full_name, "
        ":reason, "
        ":family_anamnesis, "
        ":what_pregnansy, "
        ":sick_while_pregnansy, "
        ":displacement_of_the_cervical_vertebrae, "
        ":diagnosis_after_birth, "
        ":agpar, "
        ":quality_sleep_appetite, "
        ":covid, "
        ":age_of_sosaniya, "
        ":somatic_illnesses, "
        ":brain_injuries, "
        ":poperhivaniya, "
        ":crawling, "
        ":spec_massage, "
        ":age_of_sitting, "
        ":age_of_walking, "
        ":brightness_of_syllables, "
        ":age_of_babbling, "
        ":age_of_phrase, "
        ":vaccinations, "
        ":malaise_and_cramps, "
        ":words_syllables_for_now, "
        ":asks, "
        ":main_hand, "
        ":new_places_behaviour, "
        ":family_talking, "
        ":peculiarities, "
        ":specialists, "
        ":technologies, "
        ":bicycle_riding, "
        ":roller_coaster, "
        ":fav_games, "
        ":play_alone_or_in_company, "
        ":jumping, "
        ":problem_with_dressing, "
        ":self_service, "
        ":food_chosing, "
        ":how_sleeps, "
        ":instinct_of_self_preservation"
        ")"
        );

    formQuery.bindValue(":user_id", userId);
    formQuery.bindValue(":child_full_name", formData.childFullName);
    formQuery.bindValue(":child_birth_date", formData.childBirthDate);
    formQuery.bindValue(":child_weight", formData.childWeight);
    formQuery.bindValue(":child_height", formData.childHeight);
    formQuery.bindValue(":parent_full_name", formData.parentFullName);
    formQuery.bindValue(":reason", formData.reason);
    formQuery.bindValue(":family_anamnesis", formData.familyAnamnesis);
    formQuery.bindValue(":what_pregnansy", formData.whatPregnancy);
    formQuery.bindValue(":sick_while_pregnansy", formData.sickWhilePregnancy);
    formQuery.bindValue(":displacement_of_the_cervical_vertebrae", formData.displacementOfTheCervicalVertebrae);
    formQuery.bindValue(":diagnosis_after_birth", formData.diagnosisAfterBirth);
    formQuery.bindValue(":agpar", formData.agpar);
    formQuery.bindValue(":quality_sleep_appetite", formData.qualitySleepAppetite);
    formQuery.bindValue(":covid", formData.covid);
    formQuery.bindValue(":age_of_sosaniya", formData.ageOfSosaniya);
    formQuery.bindValue(":somatic_illnesses", formData.somaticIllnesses);
    formQuery.bindValue(":brain_injuries", formData.brainInjuries);
    formQuery.bindValue(":poperhivaniya", formData.poperhivaniya);
    formQuery.bindValue(":crawling", formData.crawling);
    formQuery.bindValue(":spec_massage", formData.specMassage);
    formQuery.bindValue(":age_of_sitting", formData.ageOfSitting);
    formQuery.bindValue(":age_of_walking", formData.ageOfWalking);
    formQuery.bindValue(":brightness_of_syllables", formData.brightnessOfSyllables);
    formQuery.bindValue(":age_of_babbling", formData.ageOfBabbling);
    formQuery.bindValue(":age_of_phrase", formData.ageOfPhrase);
    formQuery.bindValue(":vaccinations", formData.vaccinations);
    formQuery.bindValue(":malaise_and_cramps", formData.malaiseAndCramps);
    formQuery.bindValue(":words_syllables_for_now", formData.wordsSyllablesForNow);
    formQuery.bindValue(":asks", formData.asks);
    formQuery.bindValue(":main_hand", formData.mainHand);
    formQuery.bindValue(":new_places_behaviour", formData.newPlacesBehaviour);
    formQuery.bindValue(":family_talking", formData.familyTalking);
    formQuery.bindValue(":peculiarities", formData.peculiarities);
    formQuery.bindValue(":specialists", formData.specialists);
    formQuery.bindValue(":technologies", formData.technologies);
    formQuery.bindValue(":bicycle_riding", formData.bicycleRiding);
    formQuery.bindValue(":roller_coaster", formData.rollerCoaster);
    formQuery.bindValue(":fav_games", formData.favGames);
    formQuery.bindValue(":play_alone_or_in_company", formData.playAloneOrInCompany);
    formQuery.bindValue(":jumping", formData.jumping);
    formQuery.bindValue(":problem_with_dressing", formData.problemWithDressing);
    formQuery.bindValue(":self_service", formData.selfService);
    formQuery.bindValue(":food_chosing", formData.foodChoosing);
    formQuery.bindValue(":how_sleeps", formData.howSleeps);
    formQuery.bindValue(":instinct_of_self_preservation", formData.instinctOfSelfPreservation);

    if (!formQuery.exec()) {
        errorMessage = "Ошибка локального сохранения анкеты: " + formQuery.lastError().text();
        db.rollback();
        return false;
    }

    bool ok = false;
    const int formId = formQuery.lastInsertId().toInt(&ok);

    if (!ok || formId <= 0) {
        errorMessage = "Анкета сохранена локально, но не удалось получить ее id.";
        db.rollback();
        return false;
    }

    if (!insertMultipleAnswersLocally(formId, "birth_features", formData.birthFeatures, errorMessage)
        || !insertMultipleAnswersLocally(formId, "somatic_features", formData.somaticFeatures, errorMessage)
        || !insertMultipleAnswersLocally(formId, "attitude_of_family_members", formData.attitudeOfFamilyMembers, errorMessage)) {
        db.rollback();
        return false;
    }

    if (!db.commit()) {
        errorMessage = "Не удалось завершить локальное сохранение анкеты: " + db.lastError().text();
        db.rollback();
        return false;
    }

    return true;
}

} // namespace

bool databasemanager::initDatabase(QString& errorMessage)
{
    // ВАЖНО: эта функция теперь отвечает именно за локальную SQLite-базу.
    // Сервер проверяется и используется отдельно в функциях из Network.
    return ensureLocalDatabase(errorMessage);
}

bool databasemanager::registerUser(const QString& login, const QString& password, QString& errorMessage)
{
    errorMessage.clear();

    const QString cleanLogin = login.trimmed();

    if (cleanLogin.isEmpty() || password.isEmpty()) {
        errorMessage = "Введите логин и пароль!";
        return false;
    }

    if (pendingPasswordHashes.contains(cleanLogin)) {
        errorMessage = "Регистрация этого пользователя уже начата. Заполните анкету или перезапустите регистрацию.";
        return false;
    }

    QString localPasswordHash;
    const int localUserId = findLocalUser(cleanLogin, &localPasswordHash, errorMessage);

    if (localUserId == -2) {
        return false;
    }

    if (localUserId >= 0) {
        errorMessage = "Пользователь с таким логином уже существует в локальной базе.";
        return false;
    }

    // Пока анкета не заполнена, пользователя на сервер не отправляем.
    // Hash временно хранится в памяти и будет сохранён локально + отправлен на сервер в saveUserForm().
    pendingPasswordHashes[cleanLogin] = hashPassword(password);
    return true;
}

bool databasemanager::loginUser(const QString& login, const QString& password, QString& errorMessage)
{
    errorMessage.clear();

    const QString cleanLogin = login.trimmed();

    if (cleanLogin.isEmpty() || password.isEmpty()) {
        errorMessage = "Введите логин и пароль!";
        return false;
    }

    QString storedHash;
    const int localUserId = findLocalUser(cleanLogin, &storedHash, errorMessage);

    if (localUserId == -2) {
        return false;
    }

    if (localUserId < 0 || storedHash.isEmpty()) {
        errorMessage = "Неверный логин или пароль.";
        return false;
    }

    if (hashPassword(password) != storedHash) {
        errorMessage = "Неверный логин или пароль.";
        return false;
    }

    return true;
}

bool databasemanager::getUserPasswordHash(const QString& login, QString& passwordHash, QString& errorMessage)
{
    errorMessage.clear();
    passwordHash.clear();

    const QString cleanLogin = login.trimmed();

    if (cleanLogin.isEmpty()) {
        errorMessage = "Логин пользователя пустой.";
        return false;
    }

    if (pendingPasswordHashes.contains(cleanLogin)) {
        passwordHash = pendingPasswordHashes.value(cleanLogin);
        return true;
    }

    const int localUserId = findLocalUser(cleanLogin, &passwordHash, errorMessage);

    if (localUserId == -2) {
        return false;
    }

    if (localUserId < 0 || passwordHash.isEmpty()) {
        errorMessage = "Hash пароля не найден в локальной базе. Если регистрация была начата до заполнения анкеты, начните регистрацию заново.";
        return false;
    }

    return true;
}

bool databasemanager::saveUserForm(const QString& login, const UserFormData& formData, QString& errorMessage)
{
    errorMessage.clear();

    const QString cleanLogin = login.trimmed();

    if (cleanLogin.isEmpty()) {
        errorMessage = "Логин пользователя пустой.";
        return false;
    }

    QString passwordHash;
    if (!getUserPasswordHash(cleanLogin, passwordHash, errorMessage)) {
        return false;
    }

    // 1. Сначала сохраняем пользователя и анкету локально, чтобы ProfileScreen
    // всегда мог прочитать данные из локальной SQLite-базы.
    if (!saveUserFormLocally(cleanLogin, passwordHash, formData, errorMessage)) {
        return false;
    }

    // 2. Затем отправляем уже полностью заполненную регистрацию на сервер.
    // Если сервер недоступен, локальная анкета всё равно уже сохранена,
    // но вызывающий код получит ошибку отправки на сервер.
    QString serverError;
    if (!sendCompletedRegistrationToServer(cleanLogin, passwordHash, formData, serverError)) {
        pendingPasswordHashes.remove(cleanLogin);
        errorMessage = "Анкета сохранена локально, но не отправлена на сервер: " + serverError;
        return false;
    }

    pendingPasswordHashes.remove(cleanLogin);
    return true;
}

QString databasemanager::getJsonSchedule(QString date, QString& errorMessage)
{
    errorMessage.clear();

    QDate parsedDate = QDate::fromString(date.trimmed(), "yyyy-MM-dd");
    if (!parsedDate.isValid()) {
        parsedDate = QDate::fromString(date.trimmed(), "dd.MM.yyyy");
    }
    if (!parsedDate.isValid()) {
        parsedDate = QDate::fromString(date.trimmed(), "d.M.yyyy");
    }
    if (!parsedDate.isValid()) {
        parsedDate = QDate::fromString(date.trimmed(), Qt::ISODate);
    }

    if (!parsedDate.isValid()) {
        errorMessage = "Некорректная дата расписания.";
        return QString();
    }

    QJsonArray rows;
    if (!selectRows(
            "schedule",
            "schedule",
            "day = " + QString::number(parsedDate.day()) +
                " AND month = " + QString::number(parsedDate.month()) +
                " AND year = " + QString::number(parsedDate.year()),
            rows,
            errorMessage
            )) {
        return QString();
    }

    if (rows.isEmpty()) {
        errorMessage = "Расписание на указанную дату не найдено.";
        return QString();
    }

    return rowString(rows.first(), 0, "schedule");
}

bool databasemanager::addImage(
    const QString& imagePath,
    const QString& homeworkType,
    const QString& homeworkSubtype,
    const QString& referenceText,
    const QString& targetSound,
    const QString& instructionText,
    QString& errorMessage
    )
{
    errorMessage.clear();

    QFile file(imagePath);

    if (!file.open(QIODevice::ReadOnly)) {
        errorMessage = "Не удалось открыть файл изображения.";
        return false;
    }

    const QByteArray imageData = file.readAll();
    file.close();

    QFileInfo fileInfo(imagePath);
    QMimeDatabase mimeDatabase;
    const QString mimeType = mimeDatabase.mimeTypeForFile(fileInfo).name();

    if (!mimeType.startsWith("image/")) {
        errorMessage = "Выбранный файл не является изображением.";
        return false;
    }

    const QString insertParams =
        "file_name, "
        "mime_type, "
        "image_data, "
        "homework_type, "
        "homework_subtype, "
        "reference_text, "
        "target_sound, "
        "instruction_text";

    const QString values =
        sqlString(fileInfo.fileName()) + ", " +
        sqlString(mimeType) + ", " +
        sqlBase64(imageData) + ", " +
        sqlString(homeworkType.trimmed()) + ", " +
        sqlString(homeworkSubtype.trimmed()) + ", " +
        sqlString(referenceText.trimmed()) + ", " +
        sqlString(targetSound.trimmed()) + ", " +
        sqlString(instructionText.trimmed());

    const QString answer = insertIntoServerDB("image_files", insertParams, values);

    return serverCommandSucceeded(answer, errorMessage, "Ошибка добавления задания на сервер.");
}

bool databasemanager::addImage(
    const QString& imagePath,
    const QString& homeworkType,
    const QString& homeworkSubtype,
    QString& errorMessage
    )
{
    return addImage(imagePath, homeworkType, homeworkSubtype, QString(), QString(), QString(), errorMessage);
}

bool databasemanager::attachImagesToUser(const QString& login, const QList<int>& imageIds, QString& errorMessage)
{
    errorMessage.clear();

    if (imageIds.isEmpty()) {
        errorMessage = "Не выбрано ни одного изображения.";
        return false;
    }

    const int userId = getUserIdByLoginFromServer(login, errorMessage);

    if (userId < 0) {
        return false;
    }

    for (int imageId : imageIds) {
        QJsonArray imageRows;
        if (!selectRows(
                "image_files",
                "id",
                "id = " + QString::number(imageId),
                imageRows,
                errorMessage
                )) {
            return false;
        }

        if (imageRows.isEmpty()) {
            errorMessage = "Изображение с id " + QString::number(imageId) + " не найдено на сервере.";
            return false;
        }

        QJsonArray existingRows;
        if (!selectRows(
                "user_image_files",
                "user_id",
                "user_id = " + QString::number(userId)
                    + " AND image_id = " + QString::number(imageId),
                existingRows,
                errorMessage
                )) {
            return false;
        }

        if (!existingRows.isEmpty()) {
            continue;
        }

        const QString answer = insertIntoServerDB(
            "user_image_files",
            "user_id, image_id",
            QString::number(userId) + ", " + QString::number(imageId)
            );

        if (!serverCommandSucceeded(answer, errorMessage, "Ошибка прикрепления изображения к пользователю на сервере.")) {
            return false;
        }
    }

    return true;
}

QList<HomeworkImageData> databasemanager::getUserHomeworkImages(const QString& login, QString& errorMessage)
{
    QList<HomeworkImageData> result;
    errorMessage.clear();

    /*
     * Раньше здесь был один тяжелый запрос через JOIN users + user_homework_types + image_files.
     * На сервере такой запрос часто зависал, особенно из-за поля image_data, поэтому пользователь
     * видел сообщение «Сервер не ответил за 7000 мс» и огромный URL.
     *
     * Теперь делаем безопасно:
     * 1) отдельно получаем id пользователя;
     * 2) отдельно получаем прикрепленные типы заданий;
     * 3) отдельно загружаем картинки из image_files по каждому типу.
     */
    const QStringList homeworkTypes = getUserHomeworkTypes(login, errorMessage);
    if (!errorMessage.isEmpty()) {
        return result;
    }

    QSet<int> addedImageIds;

    for (const QString& homeworkType : homeworkTypes) {
        QJsonArray rows;
        if (!selectRows(
                "image_files",
                homeworkImageSelectFields(),
                "COALESCE(NULLIF(homework_type, ''), 'Без типа') = " + sqlString(homeworkType.trimmed())
                    + " ORDER BY LOWER(homework_type), LOWER(homework_subtype), LOWER(file_name)",
                rows,
                errorMessage
                )) {
            return result;
        }

        for (const QJsonValue& rowValue : rows) {
            HomeworkImageData item = homeworkImageFromRow(rowValue);

            if (item.id >= 0 && addedImageIds.contains(item.id)) {
                continue;
            }

            if (item.id >= 0) {
                addedImageIds.insert(item.id);
            }

            result.append(item);
        }
    }

    return result;
}

QList<HomeworkImageData> databasemanager::getAllHomeworkImages(QString& errorMessage)
{
    QList<HomeworkImageData> result;
    errorMessage.clear();

    QJsonArray rows;
    if (!selectRows(
            "image_files",
            homeworkImageSelectFields(),
            "1=1 ORDER BY LOWER(homework_type), LOWER(homework_subtype), LOWER(file_name)",
            rows,
            errorMessage
            )) {
        return result;
    }

    for (const QJsonValue& rowValue : rows) {
        result.append(homeworkImageFromRow(rowValue));
    }

    return result;
}

QStringList databasemanager::getAllHomeworkTypes(QString& errorMessage)
{
    QStringList result;
    errorMessage.clear();

    QJsonArray rows;
    if (!selectRows(
            "image_files",
            "DISTINCT COALESCE(NULLIF(homework_type, ''), 'Без типа') AS homework_type",
            "1=1 ORDER BY LOWER(homework_type)",
            rows,
            errorMessage
            )) {
        return result;
    }

    for (const QJsonValue& rowValue : rows) {
        const QString type = rowString(rowValue, 0, "homework_type").trimmed();
        if (!type.isEmpty()) {
            result.append(type);
        }
    }

    return result;
}

bool databasemanager::attachHomeworkTypeToUser(
    const QString& login,
    const QString& homeworkType,
    QString& errorMessage
    )
{
    errorMessage.clear();

    const QString cleanedType = homeworkType.trimmed();

    if (cleanedType.isEmpty()) {
        errorMessage = "Тип задания не выбран.";
        return false;
    }

    const int userId = getUserIdByLoginFromServer(login, errorMessage);

    if (userId < 0) {
        return false;
    }

    QJsonArray typeRows;
    if (!selectRows(
            "image_files",
            "id",
            "COALESCE(NULLIF(homework_type, ''), 'Без типа') = " + sqlString(cleanedType) + " LIMIT 1",
            typeRows,
            errorMessage
            )) {
        return false;
    }

    if (typeRows.isEmpty()) {
        errorMessage = "В этом типе пока нет заданий.";
        return false;
    }

    QJsonArray existingRows;
    if (!selectRows(
            "user_homework_types",
            "user_id",
            "user_id = " + QString::number(userId)
                + " AND homework_type = " + sqlString(cleanedType),
            existingRows,
            errorMessage
            )) {
        return false;
    }

    if (!existingRows.isEmpty()) {
        return true;
    }

    const QString answer = insertIntoServerDB(
        "user_homework_types",
        "user_id, homework_type",
        QString::number(userId) + ", " + sqlString(cleanedType)
        );

    return serverCommandSucceeded(answer, errorMessage, "Ошибка прикрепления типа задания на сервере.");
}

bool databasemanager::detachHomeworkTypeFromUser(
    const QString& login,
    const QString& homeworkType,
    QString& errorMessage
    )
{
    errorMessage.clear();

    const int userId = getUserIdByLoginFromServer(login, errorMessage);

    if (userId < 0) {
        return false;
    }

    const QString answer = deleteFromServerDB(
        "user_homework_types",
        "user_id = " + QString::number(userId)
            + " AND homework_type = " + sqlString(homeworkType.trimmed())
        );

    return serverCommandSucceeded(answer, errorMessage, "Ошибка открепления типа задания на сервере.");
}

QStringList databasemanager::getUserHomeworkTypes(const QString& login, QString& errorMessage)
{
    QStringList result;
    errorMessage.clear();

    const int userId = getUserIdByLoginFromServer(login, errorMessage);
    if (userId < 0) {
        return result;
    }

    QJsonArray rows;
    if (!selectRows(
            "user_homework_types",
            "homework_type",
            "user_id = " + QString::number(userId) + " ORDER BY LOWER(homework_type)",
            rows,
            errorMessage
            )) {
        return result;
    }

    QSet<QString> addedTypes;

    for (const QJsonValue& rowValue : rows) {
        const QString type = rowString(rowValue, 0, "homework_type").trimmed();

        if (type.isEmpty() || addedTypes.contains(type)) {
            continue;
        }

        addedTypes.insert(type);
        result.append(type);
    }

    return result;
}

QList<HomeworkImageData> databasemanager::getUserHomeworkImagesByType(
    const QString& login,
    const QString& homeworkType,
    QString& errorMessage
    )
{
    QList<HomeworkImageData> result;
    errorMessage.clear();

    const QString cleanedType = homeworkType.trimmed();

    if (cleanedType.isEmpty()) {
        return result;
    }

    const int userId = getUserIdByLoginFromServer(login, errorMessage);
    if (userId < 0) {
        return result;
    }

    // Сначала проверяем, что этот тип действительно прикреплен к пользователю.
    QJsonArray assignedRows;
    if (!selectRows(
            "user_homework_types",
            "homework_type",
            "user_id = " + QString::number(userId)
                + " AND homework_type = " + sqlString(cleanedType)
                + " LIMIT 1",
            assignedRows,
            errorMessage
            )) {
        return result;
    }

    if (assignedRows.isEmpty()) {
        // Это не ошибка сервера: просто выбранный тип не назначен этому пользователю.
        return result;
    }

    QJsonArray rows;
    if (!selectRows(
            "image_files",
            homeworkImageSelectFields(),
            "COALESCE(NULLIF(homework_type, ''), 'Без типа') = " + sqlString(cleanedType)
                + " ORDER BY LOWER(homework_subtype), LOWER(file_name)",
            rows,
            errorMessage
            )) {
        return result;
    }

    for (const QJsonValue& rowValue : rows) {
        result.append(homeworkImageFromRow(rowValue));
    }

    return result;
}

HomeworkCheckResult databasemanager::checkAudioLocally(
    const QString& audioPath,
    const QString& referenceText,
    const QString& targetSound
    )
{
    return AudioQualityValidator::checkAudioFile(audioPath, referenceText, targetSound);
}

bool databasemanager::saveHomeworkAttempt(
    const QString& login,
    int imageId,
    const QString& audioPath,
    const HomeworkCheckResult& result,
    QString& errorMessage
    )
{
    return saveHomeworkAttemptToServer(login, imageId, audioPath, result, errorMessage);
}

QList<HomeworkTypeProgress> databasemanager::getUserHomeworkTypeProgress(
    const QString& login,
    QString& errorMessage
    )
{
    return loadUserHomeworkTypeProgressFromServer(login, errorMessage);
}

QList<HomeworkAttemptData> databasemanager::getUserHomeworkAttempts(const QString& login, QString& errorMessage)
{
    QList<HomeworkAttemptData> result;
    errorMessage.clear();

    const int userId = getUserIdByLoginFromServer(login, errorMessage);

    if (userId < 0) {
        return result;
    }

    QJsonArray rows;
    if (!selectRows(
            "homework_attempts JOIN image_files ON image_files.id = homework_attempts.image_id",
            "homework_attempts.id, "
            "homework_attempts.image_id, "
            "COALESCE(NULLIF(image_files.homework_type, ''), 'Без типа') AS homework_type, "
            "COALESCE(NULLIF(image_files.homework_subtype, ''), 'Без подтипа') AS homework_subtype, "
            "image_files.file_name, "
            "COALESCE(homework_attempts.audio_path, '') AS audio_path, "
            "COALESCE(homework_attempts.reference_text, '') AS reference_text, "
            "COALESCE(homework_attempts.recognized_text, '') AS recognized_text, "
            "COALESCE(homework_attempts.result, '') AS result, "
            "COALESCE(homework_attempts.score, 0) AS score, "
            "COALESCE(homework_attempts.audio_quality_status, '') AS audio_quality_status, "
            "COALESCE(homework_attempts.audio_quality_message, '') AS audio_quality_message, "
            "COALESCE(homework_attempts.feedback, '') AS feedback, "
            "COALESCE(homework_attempts.created_at, '') AS created_at",
            "homework_attempts.user_id = " + QString::number(userId)
                + " ORDER BY homework_attempts.created_at DESC",
            rows,
            errorMessage
            )) {
        return result;
    }

    for (const QJsonValue& rowValue : rows) {
        HomeworkAttemptData item;

        item.id = rowInt(rowValue, 0, "id", -1);
        item.imageId = rowInt(rowValue, 1, "image_id", -1);
        item.homeworkType = rowString(rowValue, 2, "homework_type");
        item.homeworkSubtype = rowString(rowValue, 3, "homework_subtype");
        item.fileName = rowString(rowValue, 4, "file_name");
        item.audioPath = rowString(rowValue, 5, "audio_path");
        item.referenceText = rowString(rowValue, 6, "reference_text");
        item.recognizedText = rowString(rowValue, 7, "recognized_text");
        item.result = rowString(rowValue, 8, "result");
        item.score = rowDouble(rowValue, 9, "score", 0.0);
        item.audioQualityStatus = rowString(rowValue, 10, "audio_quality_status");
        item.audioQualityMessage = rowString(rowValue, 11, "audio_quality_message");
        item.feedback = rowString(rowValue, 12, "feedback");
        item.createdAt = rowString(rowValue, 13, "created_at");

        result.append(item);
    }

    return result;
}

QList<ProfileListItem> databasemanager::getProfilesList(QString& errorMessage)
{
    QList<ProfileListItem> result;
    errorMessage.clear();

    QJsonArray rows;
    if (!selectRows(
            "user_forms "
            "JOIN users ON users.id = user_forms.user_id "
            "JOIN ("
            "   SELECT user_id, MAX(id) AS last_form_id "
            "   FROM user_forms "
            "   GROUP BY user_id"
            ") latest_forms ON latest_forms.last_form_id = user_forms.id",
            "user_forms.id AS form_id, users.id AS user_id, users.login AS login, user_forms.child_full_name AS child_full_name",
            "1=1 ORDER BY LOWER(user_forms.child_full_name)",
            rows,
            errorMessage
            )) {
        return result;
    }

    for (const QJsonValue& rowValue : rows) {
        ProfileListItem item;

        item.formId = rowInt(rowValue, 0, "form_id", -1);
        item.userId = rowInt(rowValue, 1, "user_id", -1);
        item.login = rowString(rowValue, 2, "login");
        item.childFullName = rowString(rowValue, 3, "child_full_name");

        result.append(item);
    }

    return result;
}

bool databasemanager::getUserFormById(int formId, UserFormData& formData, QString& errorMessage)
{
    errorMessage.clear();

    QJsonArray rows;
    if (!selectRows(
            "user_forms",
            userFormsSelectFields(),
            "id = " + QString::number(formId),
            rows,
            errorMessage
            )) {
        return false;
    }

    if (rows.isEmpty()) {
        errorMessage = "Анкета не найдена на сервере.";
        return false;
    }

    const QJsonValue row = rows.first();

    formData.childFullName = rowString(row, 0, "child_full_name");
    formData.childBirthDate = rowString(row, 1, "child_birth_date");
    formData.childWeight = rowString(row, 2, "child_weight");
    formData.childHeight = rowString(row, 3, "child_height");
    formData.parentFullName = rowString(row, 4, "parent_full_name");
    formData.reason = rowString(row, 5, "reason");
    formData.familyAnamnesis = rowString(row, 6, "family_anamnesis");
    formData.whatPregnancy = rowString(row, 7, "what_pregnansy");
    formData.sickWhilePregnancy = rowString(row, 8, "sick_while_pregnansy");
    formData.displacementOfTheCervicalVertebrae = rowString(row, 9, "displacement_of_the_cervical_vertebrae");
    formData.diagnosisAfterBirth = rowString(row, 10, "diagnosis_after_birth");
    formData.agpar = rowInt(row, 11, "agpar", 0);
    formData.qualitySleepAppetite = rowString(row, 12, "quality_sleep_appetite");
    formData.covid = rowString(row, 13, "covid");
    formData.ageOfSosaniya = rowString(row, 14, "age_of_sosaniya");
    formData.somaticIllnesses = rowString(row, 15, "somatic_illnesses");
    formData.brainInjuries = rowString(row, 16, "brain_injuries");
    formData.poperhivaniya = rowString(row, 17, "poperhivaniya");
    formData.crawling = rowString(row, 18, "crawling");
    formData.specMassage = rowString(row, 19, "spec_massage");
    formData.ageOfSitting = rowString(row, 20, "age_of_sitting");
    formData.ageOfWalking = rowString(row, 21, "age_of_walking");
    formData.brightnessOfSyllables = rowString(row, 22, "brightness_of_syllables");
    formData.ageOfBabbling = rowString(row, 23, "age_of_babbling");
    formData.ageOfPhrase = rowString(row, 24, "age_of_phrase");
    formData.vaccinations = rowString(row, 25, "vaccinations");
    formData.malaiseAndCramps = rowString(row, 26, "malaise_and_cramps");
    formData.wordsSyllablesForNow = rowString(row, 27, "words_syllables_for_now");
    formData.asks = rowString(row, 28, "asks");
    formData.mainHand = rowString(row, 29, "main_hand");
    formData.newPlacesBehaviour = rowString(row, 30, "new_places_behaviour");
    formData.familyTalking = rowString(row, 31, "family_talking");
    formData.peculiarities = rowString(row, 32, "peculiarities");
    formData.specialists = rowString(row, 33, "specialists");
    formData.technologies = rowString(row, 34, "technologies");
    formData.bicycleRiding = rowString(row, 35, "bicycle_riding");
    formData.rollerCoaster = rowString(row, 36, "roller_coaster");
    formData.favGames = rowString(row, 37, "fav_games");
    formData.playAloneOrInCompany = rowString(row, 38, "play_alone_or_in_company");
    formData.jumping = rowString(row, 39, "jumping");
    formData.problemWithDressing = rowString(row, 40, "problem_with_dressing");
    formData.selfService = rowString(row, 41, "self_service");
    formData.foodChoosing = rowString(row, 42, "food_chosing");
    formData.howSleeps = rowString(row, 43, "how_sleeps");
    formData.instinctOfSelfPreservation = rowString(row, 44, "instinct_of_self_preservation");

    formData.birthFeatures = loadMultipleAnswers(formId, "birth_features");
    formData.somaticFeatures = loadMultipleAnswers(formId, "somatic_features");
    formData.attitudeOfFamilyMembers = loadMultipleAnswers(formId, "attitude_of_family_members");

    return true;
}

QString databasemanager::formatUserFormData(const UserFormData& formData)
{
    auto valueOrDash = [](const QString& value) -> QString {
        const QString trimmed = value.trimmed();
        return trimmed.isEmpty() ? QString("—") : trimmed;
    };

    auto listOrDash = [](const QStringList& values) -> QString {
        QStringList cleaned;
        for (const QString& value : values) {
            const QString trimmed = value.trimmed();
            if (!trimmed.isEmpty()) {
                cleaned.append(trimmed);
            }
        }
        return cleaned.isEmpty() ? QString("—") : cleaned.join(", ");
    };

    auto addSection = [](QStringList& lines, const QString& title) {
        if (!lines.isEmpty()) {
            lines.append(QString());
        }
        lines.append("=== " + title + " ===");
    };

    auto addField = [&](QStringList& lines, const QString& title, const QString& value) {
        lines.append(title + ": " + valueOrDash(value));
    };

    QStringList lines;

    addSection(lines, "Основная информация");
    addField(lines, "ФИО ребёнка", formData.childFullName);
    addField(lines, "Дата рождения", formData.childBirthDate);
    addField(lines, "Вес", formData.childWeight);
    addField(lines, "Рост", formData.childHeight);
    addField(lines, "ФИО родителя", formData.parentFullName);
    addField(lines, "Причина обращения", formData.reason);

    addSection(lines, "Беременность и роды");
    addField(lines, "Семейный анамнез", formData.familyAnamnesis);
    addField(lines, "Какая беременность", formData.whatPregnancy);
    addField(lines, "Болели во время беременности", formData.sickWhilePregnancy);
    addField(lines, "Смещение шейных позвонков", formData.displacementOfTheCervicalVertebrae);
    addField(lines, "Диагноз после рождения", formData.diagnosisAfterBirth);
    addField(lines, "Апгар", QString::number(formData.agpar));
    lines.append("Особенности рождения: " + listOrDash(formData.birthFeatures));

    addSection(lines, "Соматическое развитие");
    addField(lines, "Сон и аппетит", formData.qualitySleepAppetite);
    addField(lines, "COVID", formData.covid);
    addField(lines, "Возраст сосания", formData.ageOfSosaniya);
    addField(lines, "Соматические заболевания", formData.somaticIllnesses);
    addField(lines, "Травмы головы", formData.brainInjuries);
    addField(lines, "Поперхивания", formData.poperhivaniya);
    lines.append("Соматические особенности: " + listOrDash(formData.somaticFeatures));

    addSection(lines, "Моторное развитие");
    addField(lines, "Ползание", formData.crawling);
    addField(lines, "Специальный массаж", formData.specMassage);
    addField(lines, "Возраст сидения", formData.ageOfSitting);
    addField(lines, "Возраст ходьбы", formData.ageOfWalking);
    addField(lines, "Езда на велосипеде", formData.bicycleRiding);
    addField(lines, "Ролики/самокат", formData.rollerCoaster);
    addField(lines, "Прыжки", formData.jumping);
    addField(lines, "Проблемы с одеванием", formData.problemWithDressing);
    addField(lines, "Самообслуживание", formData.selfService);
    addField(lines, "Выбор еды", formData.foodChoosing);
    addField(lines, "Инстинкт самосохранения", formData.instinctOfSelfPreservation);

    addSection(lines, "Речевое развитие");
    addField(lines, "Яркость слогов", formData.brightnessOfSyllables);
    addField(lines, "Возраст лепета", formData.ageOfBabbling);
    addField(lines, "Возраст фразы", formData.ageOfPhrase);
    addField(lines, "Слова/слоги сейчас", formData.wordsSyllablesForNow);
    addField(lines, "Просьбы", formData.asks);
    addField(lines, "Ведущая рука", formData.mainHand);
    addField(lines, "Речь в семье", formData.familyTalking);
    addField(lines, "Особенности", formData.peculiarities);

    addSection(lines, "Поведение и быт");
    addField(lines, "Поведение в новых местах", formData.newPlacesBehaviour);
    addField(lines, "Специалисты", formData.specialists);
    addField(lines, "Технологии", formData.technologies);
    addField(lines, "Любимые игры", formData.favGames);
    addField(lines, "Играет один/в компании", formData.playAloneOrInCompany);
    addField(lines, "Как спит", formData.howSleeps);
    addField(lines, "Вакцинации", formData.vaccinations);
    addField(lines, "Недомогания и судороги", formData.malaiseAndCramps);
    lines.append("Отношение членов семьи: " + listOrDash(formData.attitudeOfFamilyMembers));

    return lines.join("\n");
}

QString databasemanager::getUserFormTextById(int formId, QString& errorMessage)
{
    UserFormData formData;
    if (!getUserFormById(formId, formData, errorMessage)) {
        return QString();
    }

    return formatUserFormData(formData);
}

QVector<ScheduleItem> databasemanager::loadSchedule(QDate date)
{
    QString errorMessage;
    QVector<ScheduleItem> result = loadScheduleFromServer(date, errorMessage);

    if (!errorMessage.isEmpty()) {
        qDebug() << errorMessage;
    }

    return result;
}

QVector<ScheduleItem> databasemanager::loadSchedule(int day, int month, int year)
{
    return loadSchedule(QDate(year, month, day));
}

QVector<QVector<ScheduleItem>> databasemanager::loadArrSchedule(int month, int year)
{
    QString errorMessage;
    QVector<QVector<ScheduleItem>> result = loadMonthScheduleFromServer(month, year, errorMessage);

    if (!errorMessage.isEmpty()) {
        qDebug() << errorMessage;
    }

    return result;
}

bool databasemanager::bookScheduleSlot(
    const QString& login,
    const QDate& date,
    const QString& time,
    QString& errorMessage
    )
{
    return sendScheduleRequestToServer(login, date, time, errorMessage);
}

bool databasemanager::requestScheduleSlot(
    const QString& login,
    const QDate& date,
    const QString& time,
    QString& errorMessage
    )
{
    return sendScheduleRequestToServer(login, date, time, errorMessage);
}
