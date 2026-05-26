#include <QString>
#include <QStringList>
#include <QDate>
#include <QVector>
#include <QJsonObject>
#include <QList>
#include <QByteArray>

#include <QCryptographicHash>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSQLError>
#include <QIODevice>
#include <QFile>
#include <QFileInfo>
#include <QMimeDatabase>
#include "Network.h"
#include <QJsonArray>


#include "databasemanager.h"


namespace {

    QString hashPassword(const QString& password) {
        QByteArray data = password.toUtf8();

        for (int i = 0; i < 100000; ++i) {
            data = QCryptographicHash::hash(data, QCryptographicHash::Sha256);
        }

        return QString::fromLatin1(data.toHex());
    }


    bool checkDatabaseOpened(QString& errorMessage) {
        if (!QSqlDatabase::contains("qt_sql_default_connection")) {
            errorMessage = "База данных не была подключена. ";
            return false;
        }

        QSqlDatabase db = QSqlDatabase::database("qt_sql_default_connection");

        if (!db.isOpen()) {
            if (!db.open()) {
                errorMessage = "Не удалось открыть базу данных.";
                return false;
            }
        }

        return true;
    }
}


int databasemanager::getUserIdByLogin(const QString& login, QString& errorMessage) {
    QSqlQuery request;

    request.prepare(
        "SELECT id "
        "FROM users "
        "WHERE login = :login"
    );

    request.bindValue(":login", login);

    if (!request.exec()) {
        errorMessage = "Ошибка поиска пользователя: " + request.lastError().text();
        return -1;
    }

    if (!request.next()) {
        errorMessage = "Пользователь не найден.";
        return -1;
    }

    return request.value(0).toInt();
}

bool databasemanager::initDatabase(QString& errorMessage) {
    QSqlDatabase db;

    if (QSqlDatabase::contains("qt_sql_default_connection")) {
        db = QSqlDatabase::database("qt_sql_default_connection");
    }
    else {
        db = QSqlDatabase::addDatabase("QSQLITE");
        db.setDatabaseName("data.db");
    }

    if (!db.open()) {
        QString error = "Ошибка открытия базы данных: " + db.lastError().text();

        errorMessage = error;

        return false;
    }

    QSqlQuery request(db);

    if (!request.exec("PRAGMA foreign_keys = ON")) {
        errorMessage = "Ошибка включения внешних ключей: "
            + request.lastError().text();
        return false;
    }

    if (!request.exec(
        "CREATE TABLE IF NOT EXISTS schedule("
        "day INTEGER, "
        "month INTEGER, "
        "year INTEGER, "
        "schedule TEXT, "
        "PRIMARY KEY (day, month, year)"
        ")"
    )) {
        errorMessage = "Ошибка создания таблицы schedule: "
            + request.lastError().text();
        return false;
    }

    if (!request.exec(
        "CREATE TABLE IF NOT EXISTS users("
        "id INTEGER PRIMARY KEY AUTOINCREMENT, "
        "login TEXT NOT NULL UNIQUE, "
        "password_hash TEXT NOT NULL"
        ")"
    )) {
        errorMessage = "Ошибка создания таблицы users: "
            + request.lastError().text();
        return false;
    }

    /*
     * Хранилище всех заданий.
     * Здесь лежат картинки, типы, подтипы и данные для проверки речи.
     */
    if (!request.exec(
        "CREATE TABLE IF NOT EXISTS image_files ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT, "
        "file_name TEXT NOT NULL, "
        "mime_type TEXT NOT NULL, "
        "image_data BLOB NOT NULL, "
        "homework_type TEXT, "
        "homework_subtype TEXT, "
        "reference_text TEXT, "
        "target_sound TEXT, "
        "instruction_text TEXT, "
        "created_at TEXT DEFAULT CURRENT_TIMESTAMP"
        ")"
    )) {
        errorMessage = "Ошибка создания таблицы image_files: "
            + request.lastError().text();
        return false;
    }

    /*
     * Старое прикрепление отдельных картинок.
     * Пока оставляем, чтобы не ломать старый код.
     */
    if (!request.exec(
        "CREATE TABLE IF NOT EXISTS user_image_files ("
        "user_id INTEGER NOT NULL, "
        "image_id INTEGER NOT NULL, "
        "attached_at TEXT DEFAULT CURRENT_TIMESTAMP, "

        "PRIMARY KEY (user_id, image_id), "

        "FOREIGN KEY (user_id) REFERENCES users(id) "
        "ON DELETE CASCADE, "

        "FOREIGN KEY (image_id) REFERENCES image_files(id) "
        "ON DELETE CASCADE"
        ")"
    )) {
        errorMessage = "Ошибка создания таблицы user_image_files: "
            + request.lastError().text();
        return false;
    }

    /*
     * Новое прикрепление домашки:
     * пользователь -> тип задания.
     */
    if (!request.exec(
        "CREATE TABLE IF NOT EXISTS user_homework_types ("
        "user_id INTEGER NOT NULL, "
        "homework_type TEXT NOT NULL, "
        "attached_at TEXT DEFAULT CURRENT_TIMESTAMP, "

        "PRIMARY KEY (user_id, homework_type), "

        "FOREIGN KEY (user_id) REFERENCES users(id) "
        "ON DELETE CASCADE"
        ")"
    )) {
        errorMessage = "Ошибка создания таблицы user_homework_types: "
            + request.lastError().text();
        return false;
    }

    /*
     * Попытки выполнения заданий пользователем.
     */
    if (!request.exec(
        "CREATE TABLE IF NOT EXISTS homework_attempts ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT, "

        "user_id INTEGER NOT NULL, "
        "image_id INTEGER NOT NULL, "

        "audio_path TEXT, "

        "reference_text TEXT, "
        "recognized_text TEXT, "

        "result TEXT, "
        "score REAL, "

        "audio_quality_status TEXT, "
        "audio_quality_message TEXT, "

        "feedback TEXT, "
        "server_json TEXT, "

        "created_at TEXT DEFAULT CURRENT_TIMESTAMP, "

        "FOREIGN KEY (user_id) REFERENCES users(id) "
        "ON DELETE CASCADE, "

        "FOREIGN KEY (image_id) REFERENCES image_files(id) "
        "ON DELETE CASCADE"
        ")"
    )) {
        errorMessage = "Ошибка создания таблицы homework_attempts: "
            + request.lastError().text();
        return false;
    }

    if (!request.exec(
        "CREATE TABLE IF NOT EXISTS user_forms ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT, "
        "user_id INTEGER NOT NULL, "

        "child_full_name TEXT NOT NULL, "
        "child_birth_date TEXT NOT NULL, "
        "child_weight TEXT, "
        "child_height TEXT, "
        "parent_full_name TEXT NOT NULL,"
        "reason TEXT NOT NULL, "
        "family_anamnesis TEXT, "
        "what_pregnansy TEXT,"
        "sick_while_pregnansy TEXT, "
        "displacement_of_the_cervical_vertebrae TEXT,"
        "diagnosis_after_birth TEXT,"

        "agpar INTEGER,"
        "quality_sleep_appetite TEXT,"
        "covid BLOB,"
        "age_of_sosaniya TEXT,"
        "somatic_illnesses TEXT,"
        "brain_injuries TEXT,"
        "poperhivaniya TEXT,"
        "crawling TEXT,"
        "spec_massage TEXT,"
        "age_of_sitting TEXT,"
        "age_of_walking TEXT,"
        "brightness_of_syllables TEXT,"
        "age_of_babbling TEXT,"
        "age_of_phrase TEXT,"
        "vaccinations BLOB,"
        "malaise_and_cramps TEXT,"
        "words_syllables_for_now TEXT,"
        "asks TEXT,"
        "main_hand TEXT,"
        "new_places_behaviour TEXT,"
        "family_talking TEXT,"
        "peculiarities TEXT,"
        "specialists TEXT,"
        "technologies TEXT,"
        "bicycle_riding BLOB,"
        "roller_coaster INTEGER,"
        "fav_games TEXT,"
        "play_alone_or_in_company TEXT,"
        "jumping BLOB,"
        "problem_with_dressing INTEGER,"
        "self_service INTEGER,"
        "food_chosing INTEGER,"
        "how_sleeps TEXT,"
        "instinct_of_self_preservation INTEGER,"

        "created_at TEXT DEFAULT CURRENT_TIMESTAMP, "

        "FOREIGN KEY (user_id) REFERENCES users(id) "
        "ON DELETE CASCADE"
        ")"
    )) {
        errorMessage = "Ошибка создания таблицы user_forms: "
            + request.lastError().text();
        return false;
    }

    if (!request.exec(
        "CREATE TABLE IF NOT EXISTS form_multiple_answers ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT, "
        "form_id INTEGER NOT NULL, "
        "question_key TEXT NOT NULL, "
        "answer_text TEXT NOT NULL, "

        "FOREIGN KEY (form_id) REFERENCES user_forms(id) "
        "ON DELETE CASCADE"
        ")"
    )) {
        errorMessage = "Ошибка создания таблицы form_multiple_answers: "
            + request.lastError().text();
        return false;
    }

    return true;
}

bool databasemanager::registerUser(const QString& login, const QString& password, QString& errorMessage) {
    if (login.isEmpty() || password.isEmpty()) {
        errorMessage = "Введите логин и пароль!";
        return false;
    }

    if (!checkDatabaseOpened(errorMessage)) {
        return false;
    }

    QString passwordHash = hashPassword(password);

    QSqlQuery request;
    request.prepare(
        "INSERT INTO users(login, password_hash) "
        "VALUES (?, ?)"
    );

    request.addBindValue(login);
    request.addBindValue(passwordHash);

    if (!request.exec()) {
        QString sqlError = request.lastError().text();

        if (sqlError.contains("UNIQUE", Qt::CaseInsensitive)) { errorMessage = "Пользователь с таким логином уже существует. "; }
        else { errorMessage = "Ошибка регистрации: " + sqlError; }
        return false;
    }

    return true;
}

bool databasemanager::loginUser(const QString& login, const QString& password, QString& errorMessage) {
    if (login.isEmpty() || password.isEmpty()) {
        errorMessage = "Введите логин и пароль!";
        return false;
    }

    if (!checkDatabaseOpened(errorMessage)) { return false; }

    QSqlQuery request;
    request.prepare("SELECT password_hash FROM users WHERE login = :login ");
    request.bindValue(":login", login);

    if (!request.exec()) {
        errorMessage = "Ошибка входа: " + request.lastError().text();
        return false;
    }

    if (!request.next()) {
        errorMessage = "Неверный логин или пароль.";
        return false;
    }

    QString storedHash = request.value(0).toString();
    QString enteredHash = hashPassword(password);

    if (enteredHash != storedHash) {
        errorMessage = "Неверный логин или пароль.";
        return false;
    }

    return true;
}

bool databasemanager::saveUserForm(const QString& login, const UserFormData& formData, QString& errorMessage) {
    if (!checkDatabaseOpened(errorMessage)) {
        return false;
    }

    int userId = getUserIdByLogin(login, errorMessage);

    if (userId == -1) {
        return false;
    }

    QSqlDatabase db = QSqlDatabase::database();

    if (!db.transaction()) {
        errorMessage = "Не удалось начать транзакцию: " + db.lastError().text();
        return false;
    }

    QSqlQuery request;

    request.prepare(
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

    request.bindValue(":user_id", userId);
    request.bindValue(":child_full_name", formData.childFullName);
    request.bindValue(":child_birth_date", formData.childBirthDate);
    request.bindValue(":child_weight", formData.childWeight);
    request.bindValue(":child_height", formData.childHeight);
    request.bindValue(":parent_full_name", formData.parentFullName);
    request.bindValue(":reason", formData.reason);
    request.bindValue(":family_anamnesis", formData.familyAnamnesis);
    request.bindValue(":what_pregnansy", formData.whatPregnancy);
    request.bindValue(":sick_while_pregnansy", formData.sickWhilePregnancy);
    request.bindValue(":displacement_of_the_cervical_vertebrae",
        formData.displacementOfTheCervicalVertebrae);
    request.bindValue(":diagnosis_after_birth", formData.diagnosisAfterBirth);
    request.bindValue(":agpar", formData.agpar);
    request.bindValue(":quality_sleep_appetite", formData.qualitySleepAppetite);
    request.bindValue(":covid", formData.covid);
    request.bindValue(":age_of_sosaniya", formData.ageOfSosaniya);
    request.bindValue(":somatic_illnesses", formData.somaticIllnesses);
    request.bindValue(":brain_injuries", formData.brainInjuries);
    request.bindValue(":poperhivaniya", formData.poperhivaniya);
    request.bindValue(":crawling", formData.crawling);
    request.bindValue(":spec_massage", formData.specMassage);
    request.bindValue(":age_of_sitting", formData.ageOfSitting);
    request.bindValue(":age_of_walking", formData.ageOfWalking);
    request.bindValue(":brightness_of_syllables", formData.brightnessOfSyllables);
    request.bindValue(":age_of_babbling", formData.ageOfBabbling);
    request.bindValue(":age_of_phrase", formData.ageOfPhrase);
    request.bindValue(":vaccinations", formData.vaccinations);
    request.bindValue(":malaise_and_cramps", formData.malaiseAndCramps);
    request.bindValue(":words_syllables_for_now", formData.wordsSyllablesForNow);
    request.bindValue(":asks", formData.asks);
    request.bindValue(":main_hand", formData.mainHand);
    request.bindValue(":new_places_behaviour", formData.newPlacesBehaviour);
    request.bindValue(":family_talking", formData.familyTalking);
    request.bindValue(":peculiarities", formData.peculiarities);
    request.bindValue(":specialists", formData.specialists);
    request.bindValue(":technologies", formData.technologies);
    request.bindValue(":bicycle_riding", formData.bicycleRiding);
    request.bindValue(":roller_coaster", formData.rollerCoaster);
    request.bindValue(":fav_games", formData.favGames);
    request.bindValue(":play_alone_or_in_company", formData.playAloneOrInCompany);
    request.bindValue(":jumping", formData.jumping);
    request.bindValue(":problem_with_dressing", formData.problemWithDressing);
    request.bindValue(":self_service", formData.selfService);
    request.bindValue(":food_chosing", formData.foodChoosing);
    request.bindValue(":how_sleeps", formData.howSleeps);
    request.bindValue(":instinct_of_self_preservation", formData.instinctOfSelfPreservation);

    if (!request.exec()) {
        errorMessage = "Ошибка сохранения анкеты: " + request.lastError().text();
        db.rollback();
        return false;
    }

    int formId = request.lastInsertId().toInt();

    auto saveMultipleAnswers = [&](const QString& questionKey, const QStringList& answers) -> bool {
        QSqlQuery answerRequest;

        answerRequest.prepare(
            "INSERT INTO form_multiple_answers "
            "(form_id, question_key, answer_text) "
            "VALUES (:form_id, :question_key, :answer_text)"
        );

        for (const QString& answer : answers) {
            answerRequest.bindValue(":form_id", formId);
            answerRequest.bindValue(":question_key", questionKey);
            answerRequest.bindValue(":answer_text", answer);

            if (!answerRequest.exec()) {
                errorMessage = "Ошибка сохранения варианта ответа: " + answerRequest.lastError().text();
                return false;
            }
        }

        return true;
        };

    if (!saveMultipleAnswers("birth_features", formData.birthFeatures)) {
        db.rollback();
        return false;
    }

    if (!saveMultipleAnswers("somatic_features", formData.somaticFeatures)) {
        db.rollback();
        return false;
    }

    if (!saveMultipleAnswers("attitude_of_family_members", formData.attitudeOfFamilyMembers)) {
        db.rollback();
        return false;
    }

    if (!db.commit()) {
        errorMessage = "Не удалось завершить сохранение анкеты: " + db.lastError().text();
        return false;
    }

    return true;
}

bool databasemanager::addImage(const QString& imagePath, const QString& homeworkType, 
    const QString& homeworkSubtype, const QString& referenceText, 
    const QString& targetSound, const QString& instructionText, QString& errorMessage) {
    if (!checkDatabaseOpened(errorMessage)) {
        return false;
    }

    QFile file(imagePath);

    if (!file.open(QIODevice::ReadOnly)) {
        errorMessage = "Не удалось открыть файл изображения.";
        return false;
    }

    QByteArray imageData = file.readAll();
    file.close();

    QFileInfo fileInfo(imagePath);

    QMimeDatabase mimeDatabase;
    QString mimeType = mimeDatabase.mimeTypeForFile(fileInfo).name();

    if (!mimeType.startsWith("image/")) {
        errorMessage = "Выбранный файл не является изображением.";
        return false;
    }

    QSqlQuery request;

    request.prepare(
        "INSERT INTO image_files "
        "(file_name, mime_type, image_data, homework_type, homework_subtype, "
        "reference_text, target_sound, instruction_text, created_at) "
        "VALUES "
        "(:file_name, :mime_type, :image_data, :homework_type, :homework_subtype, "
        ":reference_text, :target_sound, :instruction_text, CURRENT_TIMESTAMP)"
    );

    request.bindValue(":file_name", fileInfo.fileName());
    request.bindValue(":mime_type", mimeType);
    request.bindValue(":image_data", imageData);
    request.bindValue(":homework_type", homeworkType.trimmed());
    request.bindValue(":homework_subtype", homeworkSubtype.trimmed());
    request.bindValue(":reference_text", referenceText.trimmed());
    request.bindValue(":target_sound", targetSound.trimmed());
    request.bindValue(":instruction_text", instructionText.trimmed());

    if (!request.exec()) {
        errorMessage = "Ошибка добавления задания: "
            + request.lastError().text();
        return false;
    }

    return true;
}

bool databasemanager::addImage(const QString& imagePath, const QString& homeworkType, const QString& homeworkSubtype, QString& errorMessage) {
    return addImage(imagePath, homeworkType, homeworkSubtype, QString(), QString(), QString(), errorMessage);
}

bool databasemanager::attachImagesToUser(const QString& login, const QList<int>& imageIds, QString& errorMessage) {
    if (!checkDatabaseOpened(errorMessage)) {
        return false;
    }

    if (imageIds.isEmpty()) {
        errorMessage = "Не выбрано ни одного изображения.";
        return false;
    }

    int userId = getUserIdByLogin(login, errorMessage);

    if (userId == -1) {
        return false;
    }

    QSqlDatabase db = QSqlDatabase::database();

    if (!db.transaction()) {
        errorMessage = "Не удалось начать транзакцию: " + db.lastError().text();
        return false;
    }

    for (int imageId : imageIds) {
        QSqlQuery checkImageRequest;

        checkImageRequest.prepare(
            "SELECT id FROM image_files "
            "WHERE id = :image_id"
        );

        checkImageRequest.bindValue(":image_id", imageId);

        if (!checkImageRequest.exec()) {
            db.rollback();
            errorMessage = "Ошибка проверки изображения: "
                + checkImageRequest.lastError().text();
            return false;
        }

        if (!checkImageRequest.next()) {
            db.rollback();
            errorMessage = "Изображение с id " + QString::number(imageId) + " не найдено.";
            return false;
        }

        QSqlQuery attachRequest;

        attachRequest.prepare(
            "INSERT OR IGNORE INTO user_image_files "
            "(user_id, image_id) "
            "VALUES (:user_id, :image_id)"
        );

        attachRequest.bindValue(":user_id", userId);
        attachRequest.bindValue(":image_id", imageId);

        if (!attachRequest.exec()) {
            db.rollback();
            errorMessage = "Ошибка прикрепления изображения к пользователю: " + attachRequest.lastError().text();
            return false;
        }
    }

    if (!db.commit()) {
        errorMessage = "Не удалось сохранить изменения: " + db.lastError().text();
        return false;
    }

    return true;
}

QList<HomeworkImageData> databasemanager::getUserHomeworkImages(
    const QString& login,
    QString& errorMessage
) {
    QList<HomeworkImageData> result;

    if (!checkDatabaseOpened(errorMessage)) {
        return result;
    }

    QSqlQuery request;

    request.prepare(
        "SELECT "
        "image_files.id, "
        "image_files.file_name, "
        "image_files.mime_type, "
        "image_files.image_data, "
        "COALESCE(NULLIF(image_files.homework_type, ''), 'Без типа'), "
        "COALESCE(NULLIF(image_files.homework_subtype, ''), 'Без подтипа'), "
        "COALESCE(image_files.reference_text, ''), "
        "COALESCE(image_files.target_sound, ''), "
        "COALESCE(image_files.instruction_text, '') "
        "FROM users "
        "JOIN user_homework_types "
        "ON user_homework_types.user_id = users.id "
        "JOIN image_files "
        "ON COALESCE(NULLIF(image_files.homework_type, ''), 'Без типа') = user_homework_types.homework_type "
        "WHERE users.login = :login "
        "ORDER BY "
        "LOWER(image_files.homework_type), "
        "LOWER(image_files.homework_subtype), "
        "LOWER(image_files.file_name)"
    );

    request.bindValue(":login", login);

    if (!request.exec()) {
        errorMessage = "Ошибка получения домашнего задания пользователя: "
            + request.lastError().text();
        return result;
    }

    while (request.next()) {
        HomeworkImageData item;

        item.id = request.value(0).toInt();
        item.fileName = request.value(1).toString();
        item.mimeType = request.value(2).toString();
        item.imageData = request.value(3).toByteArray();
        item.homeworkType = request.value(4).toString();
        item.homeworkSubtype = request.value(5).toString();
        item.referenceText = request.value(6).toString();
        item.targetSound = request.value(7).toString();
        item.instructionText = request.value(8).toString();

        result.append(item);
    }

    return result;
}

QList<HomeworkImageData> databasemanager::getAllHomeworkImages(
    QString& errorMessage
) {
    QList<HomeworkImageData> result;

    if (!checkDatabaseOpened(errorMessage)) {
        return result;
    }

    QSqlQuery request;

    request.prepare(
        "SELECT "
        "id, "
        "file_name, "
        "mime_type, "
        "image_data, "
        "COALESCE(NULLIF(homework_type, ''), 'Без типа'), "
        "COALESCE(NULLIF(homework_subtype, ''), 'Без подтипа'), "
        "COALESCE(reference_text, ''), "
        "COALESCE(target_sound, ''), "
        "COALESCE(instruction_text, '') "
        "FROM image_files "
        "ORDER BY "
        "LOWER(homework_type), "
        "LOWER(homework_subtype), "
        "LOWER(file_name)"
    );

    if (!request.exec()) {
        errorMessage = "Ошибка получения хранилища заданий: "
            + request.lastError().text();
        return result;
    }

    while (request.next()) {
        HomeworkImageData item;

        item.id = request.value(0).toInt();
        item.fileName = request.value(1).toString();
        item.mimeType = request.value(2).toString();
        item.imageData = request.value(3).toByteArray();
        item.homeworkType = request.value(4).toString();
        item.homeworkSubtype = request.value(5).toString();
        item.referenceText = request.value(6).toString();
        item.targetSound = request.value(7).toString();
        item.instructionText = request.value(8).toString();

        result.append(item);
    }

    return result;
}

QStringList databasemanager::getAllHomeworkTypes(QString& errorMessage)
{
    QStringList result;

    if (!checkDatabaseOpened(errorMessage)) {
        return result;
    }

    QSqlQuery request;

    request.prepare(
        "SELECT DISTINCT "
        "COALESCE(NULLIF(homework_type, ''), 'Без типа') "
        "FROM image_files "
        "ORDER BY LOWER(homework_type)"
    );

    if (!request.exec()) {
        errorMessage = "Ошибка получения типов заданий: "
            + request.lastError().text();
        return result;
    }

    while (request.next()) {
        result.append(request.value(0).toString());
    }

    return result;
}

bool databasemanager::attachHomeworkTypeToUser(
    const QString& login,
    const QString& homeworkType,
    QString& errorMessage
) {
    if (!checkDatabaseOpened(errorMessage)) {
        return false;
    }

    const QString cleanedType = homeworkType.trimmed();

    if (cleanedType.isEmpty()) {
        errorMessage = "Тип задания не выбран.";
        return false;
    }

    int userId = getUserIdByLogin(login, errorMessage);

    if (userId == -1) {
        return false;
    }

    QSqlQuery checkRequest;

    checkRequest.prepare(
        "SELECT COUNT(*) "
        "FROM image_files "
        "WHERE COALESCE(NULLIF(homework_type, ''), 'Без типа') = :homework_type"
    );

    checkRequest.bindValue(":homework_type", cleanedType);

    if (!checkRequest.exec()) {
        errorMessage = "Ошибка проверки типа задания: "
            + checkRequest.lastError().text();
        return false;
    }

    checkRequest.next();

    if (checkRequest.value(0).toInt() == 0) {
        errorMessage = "В этом типе пока нет заданий.";
        return false;
    }

    QSqlQuery request;

    request.prepare(
        "INSERT OR IGNORE INTO user_homework_types "
        "(user_id, homework_type) "
        "VALUES (:user_id, :homework_type)"
    );

    request.bindValue(":user_id", userId);
    request.bindValue(":homework_type", cleanedType);

    if (!request.exec()) {
        errorMessage = "Ошибка прикрепления типа задания: "
            + request.lastError().text();
        return false;
    }

    return true;
}

bool databasemanager::detachHomeworkTypeFromUser(
    const QString& login,
    const QString& homeworkType,
    QString& errorMessage
) {
    if (!checkDatabaseOpened(errorMessage)) {
        return false;
    }

    int userId = getUserIdByLogin(login, errorMessage);

    if (userId == -1) {
        return false;
    }

    QSqlQuery request;

    request.prepare(
        "DELETE FROM user_homework_types "
        "WHERE user_id = :user_id "
        "AND homework_type = :homework_type"
    );

    request.bindValue(":user_id", userId);
    request.bindValue(":homework_type", homeworkType.trimmed());

    if (!request.exec()) {
        errorMessage = "Ошибка открепления типа задания: "
            + request.lastError().text();
        return false;
    }

    return true;
}

QStringList databasemanager::getUserHomeworkTypes(
    const QString& login,
    QString& errorMessage
) {
    QStringList result;

    if (!checkDatabaseOpened(errorMessage)) {
        return result;
    }

    QSqlQuery request;

    request.prepare(
        "SELECT user_homework_types.homework_type "
        "FROM users "
        "JOIN user_homework_types "
        "ON user_homework_types.user_id = users.id "
        "WHERE users.login = :login "
        "ORDER BY LOWER(user_homework_types.homework_type)"
    );

    request.bindValue(":login", login);

    if (!request.exec()) {
        errorMessage = "Ошибка получения типов домашнего задания: "
            + request.lastError().text();
        return result;
    }

    while (request.next()) {
        result.append(request.value(0).toString());
    }

    return result;
}

QList<HomeworkImageData> databasemanager::getUserHomeworkImagesByType(
    const QString& login,
    const QString& homeworkType,
    QString& errorMessage
) {
    QList<HomeworkImageData> result;

    if (!checkDatabaseOpened(errorMessage)) {
        return result;
    }

    QSqlQuery request;

    request.prepare(
        "SELECT "
        "image_files.id, "
        "image_files.file_name, "
        "image_files.mime_type, "
        "image_files.image_data, "
        "COALESCE(NULLIF(image_files.homework_type, ''), 'Без типа'), "
        "COALESCE(NULLIF(image_files.homework_subtype, ''), 'Без подтипа'), "
        "COALESCE(image_files.reference_text, ''), "
        "COALESCE(image_files.target_sound, ''), "
        "COALESCE(image_files.instruction_text, '') "
        "FROM users "
        "JOIN user_homework_types "
        "ON user_homework_types.user_id = users.id "
        "JOIN image_files "
        "ON COALESCE(NULLIF(image_files.homework_type, ''), 'Без типа') = user_homework_types.homework_type "
        "WHERE users.login = :login "
        "AND user_homework_types.homework_type = :homework_type "
        "ORDER BY "
        "LOWER(image_files.homework_subtype), "
        "LOWER(image_files.file_name)"
    );

    request.bindValue(":login", login);
    request.bindValue(":homework_type", homeworkType.trimmed());

    if (!request.exec()) {
        errorMessage = "Ошибка получения заданий выбранного типа: "
            + request.lastError().text();
        return result;
    }

    while (request.next()) {
        HomeworkImageData item;

        item.id = request.value(0).toInt();
        item.fileName = request.value(1).toString();
        item.mimeType = request.value(2).toString();
        item.imageData = request.value(3).toByteArray();
        item.homeworkType = request.value(4).toString();
        item.homeworkSubtype = request.value(5).toString();
        item.referenceText = request.value(6).toString();
        item.targetSound = request.value(7).toString();
        item.instructionText = request.value(8).toString();

        result.append(item);
    }

    return result;
}

bool databasemanager::saveHomeworkAttempt(
    const QString& login,
    int imageId,
    const QString& audioPath,
    const HomeworkCheckResult& result,
    QString& errorMessage
) {
    if (!checkDatabaseOpened(errorMessage)) {
        return false;
    }

    int userId = getUserIdByLogin(login, errorMessage);

    if (userId == -1) {
        return false;
    }

    QSqlQuery checkImageRequest;

    checkImageRequest.prepare(
        "SELECT id FROM image_files WHERE id = :image_id"
    );

    checkImageRequest.bindValue(":image_id", imageId);

    if (!checkImageRequest.exec()) {
        errorMessage = "Ошибка проверки задания: "
            + checkImageRequest.lastError().text();
        return false;
    }

    if (!checkImageRequest.next()) {
        errorMessage = "Задание не найдено.";
        return false;
    }

    QSqlQuery request;

    request.prepare(
        "INSERT INTO homework_attempts ("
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
        "server_json"
        ") VALUES ("
        ":user_id, "
        ":image_id, "
        ":audio_path, "
        ":reference_text, "
        ":recognized_text, "
        ":result, "
        ":score, "
        ":audio_quality_status, "
        ":audio_quality_message, "
        ":feedback, "
        ":server_json"
        ")"
    );

    request.bindValue(":user_id", userId);
    request.bindValue(":image_id", imageId);
    request.bindValue(":audio_path", audioPath);
    request.bindValue(":reference_text", result.referenceText);
    request.bindValue(":recognized_text", result.recognizedText);
    request.bindValue(":result", result.result);
    request.bindValue(":score", result.score);
    request.bindValue(":audio_quality_status", result.audioQualityStatus);
    request.bindValue(":audio_quality_message", result.audioQualityMessage);
    request.bindValue(":feedback", result.feedback);
    request.bindValue(":server_json", result.rawJson);

    if (!request.exec()) {
        errorMessage = "Ошибка сохранения попытки: "
            + request.lastError().text();
        return false;
    }

    return true;
}

QList<HomeworkTypeProgress> databasemanager::getUserHomeworkTypeProgress(
    const QString& login,
    QString& errorMessage
) {
    QList<HomeworkTypeProgress> result;

    if (!checkDatabaseOpened(errorMessage)) {
        return result;
    }

    QSqlQuery request;

    request.prepare(
        "SELECT "
        "COALESCE(NULLIF(image_files.homework_type, ''), 'Без типа'), "
        "COALESCE(NULLIF(image_files.homework_subtype, ''), 'Без подтипа'), "
        "COALESCE(homework_attempts.result, ''), "
        "COALESCE(homework_attempts.score, 0), "
        "COALESCE(homework_attempts.created_at, '') "
        "FROM homework_attempts "
        "JOIN users ON users.id = homework_attempts.user_id "
        "JOIN image_files ON image_files.id = homework_attempts.image_id "
        "WHERE users.login = :login "
        "ORDER BY image_files.homework_type, homework_attempts.created_at DESC"
    );

    request.bindValue(":login", login);

    if (!request.exec()) {
        errorMessage = "Ошибка получения прогресса пользователя: "
            + request.lastError().text();
        return result;
    }

    QMap<QString, HomeworkTypeProgress> progressByType;

    while (request.next()) {
        const QString type = request.value(0).toString();
        const QString subtype = request.value(1).toString();
        const QString attemptResult = request.value(2).toString();
        const double score = request.value(3).toDouble();
        const QString createdAt = request.value(4).toString();

        HomeworkTypeProgress progress = progressByType.value(type);
        progress.homeworkType = type;
        progress.attemptsCount++;

        if (progress.bestScore < 0 || score > progress.bestScore) {
            progress.bestScore = score;
            progress.bestSubtype = subtype;
            progress.bestResult = attemptResult;
        }

        if (progress.worstScore < 0 || score < progress.worstScore) {
            progress.worstScore = score;
            progress.worstSubtype = subtype;
            progress.worstResult = attemptResult;
        }

        if (createdAt > progress.lastAttemptDate) {
            progress.lastAttemptDate = createdAt;
        }

        progressByType[type] = progress;
    }

    for (const HomeworkTypeProgress& item : progressByType) {
        result.append(item);
    }

    return result;
}

QList<HomeworkAttemptData> databasemanager::getUserHomeworkAttempts(
    const QString& login,
    QString& errorMessage
) {
    QList<HomeworkAttemptData> result;

    if (!checkDatabaseOpened(errorMessage)) {
        return result;
    }

    QSqlQuery request;

    request.prepare(
        "SELECT "
        "homework_attempts.id, "
        "homework_attempts.image_id, "
        "COALESCE(NULLIF(image_files.homework_type, ''), 'Без типа'), "
        "COALESCE(NULLIF(image_files.homework_subtype, ''), 'Без подтипа'), "
        "image_files.file_name, "
        "COALESCE(homework_attempts.audio_path, ''), "
        "COALESCE(homework_attempts.reference_text, ''), "
        "COALESCE(homework_attempts.recognized_text, ''), "
        "COALESCE(homework_attempts.result, ''), "
        "COALESCE(homework_attempts.score, 0), "
        "COALESCE(homework_attempts.audio_quality_status, ''), "
        "COALESCE(homework_attempts.audio_quality_message, ''), "
        "COALESCE(homework_attempts.feedback, ''), "
        "COALESCE(homework_attempts.created_at, '') "
        "FROM homework_attempts "
        "JOIN users ON users.id = homework_attempts.user_id "
        "JOIN image_files ON image_files.id = homework_attempts.image_id "
        "WHERE users.login = :login "
        "ORDER BY homework_attempts.created_at DESC"
    );

    request.bindValue(":login", login);

    if (!request.exec()) {
        errorMessage = "Ошибка получения истории попыток: "
            + request.lastError().text();
        return result;
    }

    while (request.next()) {
        HomeworkAttemptData item;

        item.id = request.value(0).toInt();
        item.imageId = request.value(1).toInt();
        item.homeworkType = request.value(2).toString();
        item.homeworkSubtype = request.value(3).toString();
        item.fileName = request.value(4).toString();
        item.audioPath = request.value(5).toString();
        item.referenceText = request.value(6).toString();
        item.recognizedText = request.value(7).toString();
        item.result = request.value(8).toString();
        item.score = request.value(9).toDouble();
        item.audioQualityStatus = request.value(10).toString();
        item.audioQualityMessage = request.value(11).toString();
        item.feedback = request.value(12).toString();
        item.createdAt = request.value(13).toString();

        result.append(item);
    }

    return result;
}

QList<ProfileListItem> databasemanager::getProfilesList(QString& errorMessage)
{
    QList<ProfileListItem> result;

    if (!checkDatabaseOpened(errorMessage)) {
        return result;
    }

    QSqlQuery request;

    request.prepare(
        "SELECT "
        "user_forms.id, "
        "users.id, "
        "users.login, "
        "user_forms.child_full_name "
        "FROM user_forms "
        "JOIN users ON users.id = user_forms.user_id "
        "JOIN ("
        "   SELECT user_id, MAX(id) AS last_form_id "
        "   FROM user_forms "
        "   GROUP BY user_id"
        ") latest_forms ON latest_forms.last_form_id = user_forms.id "
        "ORDER BY LOWER(user_forms.child_full_name)"
    );

    if (!request.exec()) {
        errorMessage = "Ошибка получения списка профилей: "
            + request.lastError().text();
        return result;
    }

    while (request.next()) {
        ProfileListItem item;

        item.formId = request.value(0).toInt();
        item.userId = request.value(1).toInt();
        item.login = request.value(2).toString();
        item.childFullName = request.value(3).toString();

        result.append(item);
    }

    return result;
}

bool databasemanager::getUserFormById(
    int formId,
    UserFormData& formData,
    QString& errorMessage
) {
    if (!checkDatabaseOpened(errorMessage)) {
        return false;
    }

    QSqlQuery request;

    request.prepare(
        "SELECT "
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
        "instinct_of_self_preservation "
        "FROM user_forms "
        "WHERE id = :form_id"
    );

    request.bindValue(":form_id", formId);

    if (!request.exec()) {
        errorMessage = "Ошибка загрузки анкеты: "
            + request.lastError().text();
        return false;
    }

    if (!request.next()) {
        errorMessage = "Анкета не найдена.";
        return false;
    }

    formData.childFullName = request.value(0).toString();
    formData.childBirthDate = request.value(1).toString();
    formData.childWeight = request.value(2).toString();
    formData.childHeight = request.value(3).toString();
    formData.parentFullName = request.value(4).toString();

    formData.reason = request.value(5).toString();
    formData.familyAnamnesis = request.value(6).toString();
    formData.whatPregnancy = request.value(7).toString();
    formData.sickWhilePregnancy = request.value(8).toString();
    formData.displacementOfTheCervicalVertebrae = request.value(9).toString();
    formData.diagnosisAfterBirth = request.value(10).toString();

    formData.agpar = request.value(11).toInt();

    formData.qualitySleepAppetite = request.value(12).toString();
    formData.covid = request.value(13).toString();
    formData.ageOfSosaniya = request.value(14).toString();
    formData.somaticIllnesses = request.value(15).toString();
    formData.brainInjuries = request.value(16).toString();
    formData.poperhivaniya = request.value(17).toString();
    formData.crawling = request.value(18).toString();
    formData.specMassage = request.value(19).toString();
    formData.ageOfSitting = request.value(20).toString();
    formData.ageOfWalking = request.value(21).toString();
    formData.brightnessOfSyllables = request.value(22).toString();
    formData.ageOfBabbling = request.value(23).toString();
    formData.ageOfPhrase = request.value(24).toString();
    formData.vaccinations = request.value(25).toString();
    formData.malaiseAndCramps = request.value(26).toString();
    formData.wordsSyllablesForNow = request.value(27).toString();
    formData.asks = request.value(28).toString();
    formData.mainHand = request.value(29).toString();
    formData.newPlacesBehaviour = request.value(30).toString();
    formData.familyTalking = request.value(31).toString();
    formData.peculiarities = request.value(32).toString();
    formData.specialists = request.value(33).toString();
    formData.technologies = request.value(34).toString();
    formData.bicycleRiding = request.value(35).toString();
    formData.rollerCoaster = request.value(36).toString();
    formData.favGames = request.value(37).toString();
    formData.playAloneOrInCompany = request.value(38).toString();
    formData.jumping = request.value(39).toString();
    formData.problemWithDressing = request.value(40).toString();
    formData.selfService = request.value(41).toString();
    formData.foodChoosing = request.value(42).toString();
    formData.howSleeps = request.value(43).toString();
    formData.instinctOfSelfPreservation = request.value(44).toString();

    auto loadMultipleAnswers = [&](const QString& questionKey) -> QStringList {
        QStringList answers;

        QSqlQuery answersRequest;
        answersRequest.prepare(
            "SELECT answer_text "
            "FROM form_multiple_answers "
            "WHERE form_id = :form_id "
            "AND question_key = :question_key "
            "ORDER BY id"
        );

        answersRequest.bindValue(":form_id", formId);
        answersRequest.bindValue(":question_key", questionKey);

        if (!answersRequest.exec()) {
            return answers;
        }

        while (answersRequest.next()) {
            answers.append(answersRequest.value(0).toString());
        }

        return answers;
        };

    formData.birthFeatures =
        loadMultipleAnswers("birth_features");

    formData.somaticFeatures =
        loadMultipleAnswers("somatic_features");

    formData.attitudeOfFamilyMembers =
        loadMultipleAnswers("attitude_of_family_members");

    return true;
}

QVector<ScheduleItem> databasemanager::loadSchedule(QDate date) { return databasemanager::loadSchedule(date.day(), date.month(), date.year()); }
QVector<ScheduleItem> databasemanager::loadSchedule(int day, int month, int year) {
    QVector<ScheduleItem> schedule;

    QString jsonString = selectFromServerDB("schedule", "schedule",
        "day=" + QString::number(day) + " AND month=" + QString::number(month) + " AND year=" + QString::number(year));

    // Очистка строки от лишних пробелов и экранированных символов
    jsonString = jsonString.trimmed();

    // Удаляем экранированные кавычки
    jsonString.replace("\\\"", "\"");

    // Удаляем лишние пробелы в начале и конце, которые вы добавляли
    
    jsonString[0] = ' ';
    jsonString[1] = ' ';
    jsonString[2] = ' ';
    jsonString[jsonString.size() - 1] = ' ';
    jsonString[jsonString.size() - 2] = ' ';
    jsonString[jsonString.size() - 3] = ' ';

    // qDebug() << "Clean JSON string:" << jsonString;

    if (jsonString == "[]" || jsonString.isEmpty()) {
        qDebug() << "На этот день нет расписания";
        return schedule;
    }

    QJsonParseError parseError;
    QJsonDocument doc = QJsonDocument::fromJson(jsonString.toUtf8(), &parseError);

    if (parseError.error != QJsonParseError::NoError) {
        qDebug() << "Ошибка парсинга JSON:" << parseError.errorString();
        qDebug() << "Строка:" << jsonString;
        return schedule;
    }

    // Проверяем, что корневой элемент - массив
    if (!doc.isArray()) {
        qDebug() << "Корневой элемент не является массивом";
        return schedule;
    }

    QJsonArray scheduleArray = doc.array();

    // Обрабатываем все элементы массива напрямую
    for (QJsonValue value : scheduleArray) {
        if (!value.isObject()) {
            qDebug() << "Элемент не является объектом";
            continue;
        }

        QJsonObject obj = value.toObject();

        if (!obj.contains("time") || !obj.contains("user") || !obj.contains("day")) {
            qDebug() << "Объект не содержит обязательных полей";
            continue;
        }

        ScheduleItem item;
        item.time = obj["time"].toString();
        item.user = obj["user"].toString();

        int itemDay = obj["day"].toInt();
        item.date = QDate(year, month, itemDay);

        if (!item.date.isValid()) {
            qDebug() << "Неверная дата:" << year << month << itemDay;
            continue;
        }

        if (!item.time.isEmpty() && !item.user.isEmpty()) {
            schedule.append(item);
        }
    }

    qDebug() << "Загружено записей:" << schedule.size();
    return schedule;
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


