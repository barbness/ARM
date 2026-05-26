#ifndef HOMEWORKCHECKCLIENT_H
#define HOMEWORKCHECKCLIENT_H

#include <QObject>
#include <QHash>
#include <QString>

#include "databasemanager.h"

class QNetworkAccessManager;
class QNetworkReply;

struct HomeworkCheckRequestContext {
    int imageId = -1;

    QString referenceText;
    QString audioQualityStatus;
    QString audioQualityMessage;
};

class HomeworkCheckClient : public QObject
{
    Q_OBJECT

public:
    explicit HomeworkCheckClient(QObject *parent = nullptr);

    void setServerUrl(const QString &url);

    void checkAttempt(
        const QString &audioPath,
        const QString &login,
        const HomeworkImageData &item,
        const QString &audioQualityStatus,
        const QString &audioQualityMessage
        );

signals:
    void checkFinished(int imageId, const HomeworkCheckResult &result);
    void checkFailed(int imageId, const QString &errorMessage);

private slots:
    void onReplyFinished();

private:
    QNetworkAccessManager *networkManager = nullptr;
    QString serverUrl = "http://127.0.0.1:2000/evaluate/homework";

    QHash<QNetworkReply*, HomeworkCheckRequestContext> replyContexts;

    QString contentTypeForFile(const QString &audioPath) const;
};

#endif // HOMEWORKCHECKCLIENT_H