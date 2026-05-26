#ifndef DATABASEMANAGER_H
#define DATABASEMANAGER_H

#include <QString>
#include <QStringList>
#include <QList>
#include <QByteArray>
#include <QDate>
#include <QVector>
#include <QJsonObject>

struct UserFormData {
    QString childFullName;
    QString childBirthDate;
    QString childWeight;
    QString childHeight;
    QString parentFullName;

    QString reason;
    QString familyAnamnesis;
    QString whatPregnancy;
    QString sickWhilePregnancy;
    QString displacementOfTheCervicalVertebrae;
    QString diagnosisAfterBirth;

    int agpar = 0;

    QString qualitySleepAppetite;
    QString ageOfSosaniya;
    QString somaticIllnesses;
    QString brainInjuries;
    QString poperhivaniya;
    QString crawling;
    QString specMassage;
    QString ageOfSitting;
    QString ageOfWalking;
    QString brightnessOfSyllables;
    QString ageOfBabbling;
    QString ageOfPhrase;

    QString malaiseAndCramps;
    QString wordsSyllablesForNow;
    QString asks;
    QString mainHand;
    QString newPlacesBehaviour;
    QString familyTalking;
    QString peculiarities;
    QString specialists;
    QString technologies;
    QString favGames;
    QString playAloneOrInCompany;
    QString howSleeps;

    // одиночный ответ в виде текста
    QString covid;
    QString vaccinations;
    QString bicycleRiding;
    QString rollerCoaster;
    QString jumping;
    QString problemWithDressing;
    QString selfService;
    QString foodChoosing;
    QString instinctOfSelfPreservation;

    // множественный выбор
    QStringList birthFeatures;
    QStringList somaticFeatures;
    QStringList attitudeOfFamilyMembers;
};

struct HomeworkImageData {
    int id = -1;

    QString fileName;
    QString mimeType;
    QByteArray imageData;

    QString homeworkType;
    QString homeworkSubtype;

    // Нужно для проверки задания
    QString referenceText;     // что ребёнок должен сказать
    QString targetSound;       // какой звук тренируем
    QString instructionText;   // инструкция на экране
};

struct HomeworkCheckResult {
    bool success = false;

    QString result;              // ok / suspicious / bad
    double score = 0.0;

    QString referenceText;       // что ожидалось
    QString recognizedText;      // что распознал сервер

    QString audioQualityStatus;  // ok / too_small / file_missing и т.п.
    QString audioQualityMessage;

    QString feedback;            // комментарий для пользователя
    QString rawJson;             // полный JSON ответа сервера
};

struct HomeworkTypeProgress {
    QString homeworkType;

    int attemptsCount = 0;

    double bestScore = -1.0;
    QString bestResult;
    QString bestSubtype;

    double worstScore = -1.0;
    QString worstResult;
    QString worstSubtype;

    QString lastAttemptDate;
};

struct HomeworkAttemptData {
    int id = -1;
    int imageId = -1;

    QString homeworkType;
    QString homeworkSubtype;
    QString fileName;

    QString audioPath;

    QString referenceText;
    QString recognizedText;

    QString result;
    double score = 0.0;

    QString audioQualityStatus;
    QString audioQualityMessage;

    QString feedback;
    QString createdAt;
};

struct ProfileListItem {
    int formId = -1;
    int userId = -1;
    QString login;
    QString childFullName;
};

struct ScheduleItem {
    QDate date;
    QString time;
    QString user;

    ScheduleItem() {}

    ScheduleItem(QDate d, QString t, QString u) {
        date = d;
        time = t;
        user = u;
    }

    ScheduleItem(QJsonObject qjo, QDate d) {
        user = qjo["user"].toString();
        time = qjo["time"].toString();

        date = QDate(
            d.year(),
            d.month(),
            qjo["day"].toInt()
            );
    }
};

namespace databasemanager {
    bool initDatabase(QString &errorMessage);
    bool registerUser(const QString& login, const QString& password, QString& errorMessage);
    bool loginUser(const QString& login, const QString& password, QString& errorMessage);

    // Нужен для локального сохранения анкеты и финальной отправки регистрации на сервер.
    // До заполнения анкеты hash хранится в памяти, после заполнения — в локальной таблице users.
    bool getUserPasswordHash(const QString& login, QString& passwordHash, QString& errorMessage);

    // Сначала сохраняет пользователя и анкету локально, затем отправляет готовую регистрацию на сервер через Network.
    bool saveUserForm(const QString& login, const UserFormData& formData, QString& errorMessage);
    bool attachImagesToUser(const QString& login, const QList<int>& imageIds, QString& errorMessage);
    QList<HomeworkImageData> getUserHomeworkImages(const QString& login, QString& errorMessage);

    bool addImage(const QString& imagePath, const QString& homeworkType, const QString& homeworkSubtype, const QString& referenceText, const QString& targetSound, const QString& instructionText, QString& errorMessage);
    bool addImage(const QString& imagePath, const QString& homeworkType, const QString& homeworkSubtype, QString& errorMessage);

    QList<HomeworkImageData> getAllHomeworkImages(QString& errorMessage);
    QStringList getAllHomeworkTypes(QString& errorMessage);

    bool attachHomeworkTypeToUser(const QString& login, const QString& homeworkType, QString& errorMessage);
    bool detachHomeworkTypeFromUser(const QString& login, const QString& homeworkType, QString& errorMessage);
    QStringList getUserHomeworkTypes(const QString& login, QString& errorMessage);
    QList<HomeworkImageData> getUserHomeworkImagesByType(const QString& login, const QString& homeworkType, QString& errorMessage);
    HomeworkCheckResult checkAudioLocally(const QString& audioPath, const QString& referenceText = QString(), const QString& targetSound = QString());
    bool saveHomeworkAttempt(const QString& login, int imageId, const QString& audioPath, const HomeworkCheckResult& result, QString& errorMessage);
    QList<HomeworkTypeProgress> getUserHomeworkTypeProgress(const QString& login, QString& errorMessage);
    QList<HomeworkAttemptData> getUserHomeworkAttempts(const QString& login, QString& errorMessage);
    QList<ProfileListItem> getProfilesList(QString& errorMessage);
    bool getUserFormById(int formId, UserFormData& formData, QString& errorMessage);
    QString formatUserFormData(const UserFormData& formData);
    QString getUserFormTextById(int formId, QString& errorMessage);
    QString getJsonSchedule(QString date, QString& errorMessage);

    QVector<ScheduleItem> loadSchedule(QDate date);
    QVector<ScheduleItem> loadSchedule(int day, int month, int year);
    QVector<QVector<ScheduleItem>> loadArrSchedule(int month, int year);

    bool bookScheduleSlot(const QString& login, const QDate& date, const QString& time, QString& errorMessage);

    bool requestScheduleSlot(const QString& login, const QDate& date, const QString& time, QString& errorMessage);
}

#endif // DATABASEMANAGER_H