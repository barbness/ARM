#include "homeworkcheckclient.h"

#include <QFile>
#include <QFileInfo>
#include <QHttpMultiPart>
#include <QHttpPart>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>

HomeworkCheckClient::HomeworkCheckClient(QObject *parent)
    : QObject(parent)
{
    networkManager = new QNetworkAccessManager(this);
}

void HomeworkCheckClient::setServerUrl(const QString &url)
{
    if (!url.trimmed().isEmpty()) {
        serverUrl = url.trimmed();
    }
}

void HomeworkCheckClient::checkAttempt(
    const QString &audioPath,
    const QString &login,
    const HomeworkImageData &item,
    const QString &audioQualityStatus,
    const QString &audioQualityMessage
    ) {
    QFile *audioFile = new QFile(audioPath);

    if (!audioFile->open(QIODevice::ReadOnly)) {
        emit checkFailed(item.id, "Не удалось открыть аудиофайл для отправки.");
        audioFile->deleteLater();
        return;
    }

    QHttpMultiPart *multiPart =
        new QHttpMultiPart(QHttpMultiPart::FormDataType);

    auto addTextPart = [multiPart](const QString &name, const QString &value) {
        QHttpPart part;

        part.setHeader(
            QNetworkRequest::ContentDispositionHeader,
            QVariant(QString("form-data; name=\"%1\"").arg(name))
            );

        part.setBody(value.toUtf8());
        multiPart->append(part);
    };

    QFileInfo fileInfo(audioPath);

    QHttpPart audioPart;

    audioPart.setHeader(
        QNetworkRequest::ContentDispositionHeader,
        QVariant(
            QString("form-data; name=\"audio_file\"; filename=\"%1\"")
                .arg(fileInfo.fileName())
            )
        );

    audioPart.setHeader(
        QNetworkRequest::ContentTypeHeader,
        QVariant(contentTypeForFile(audioPath))
        );

    audioPart.setBodyDevice(audioFile);

    // Файл нельзя удалять вручную до завершения запроса.
    // Поэтому отдаём владение multipart-объекту.
    audioFile->setParent(multiPart);

    multiPart->append(audioPart);

    addTextPart("login", login);
    addTextPart("image_id", QString::number(item.id));
    addTextPart("homework_type", item.homeworkType);
    addTextPart("homework_subtype", item.homeworkSubtype);
    addTextPart("reference_text", item.referenceText);
    addTextPart("target_sound", item.targetSound);

    QNetworkRequest request;
    request.setUrl(QUrl(serverUrl));

    QNetworkReply *reply = networkManager->post(request, multiPart);

    // Multipart должен жить до конца запроса.
    multiPart->setParent(reply);

    HomeworkCheckRequestContext context;
    context.imageId = item.id;
    context.referenceText = item.referenceText;
    context.audioQualityStatus = audioQualityStatus;
    context.audioQualityMessage = audioQualityMessage;

    replyContexts.insert(reply, context);

    connect(reply,
            &QNetworkReply::finished,
            this,
            &HomeworkCheckClient::onReplyFinished);
}

void HomeworkCheckClient::onReplyFinished()
{
    QNetworkReply *reply = qobject_cast<QNetworkReply*>(sender());

    if (!reply) {
        return;
    }

    const HomeworkCheckRequestContext context =
        replyContexts.take(reply);

    const int imageId = context.imageId;

    if (reply->error() != QNetworkReply::NoError) {
        emit checkFailed(imageId, reply->errorString());
        reply->deleteLater();
        return;
    }

    const QByteArray responseData = reply->readAll();

    QJsonParseError parseError;
    const QJsonDocument document =
        QJsonDocument::fromJson(responseData, &parseError);

    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        emit checkFailed(
            imageId,
            "Сервер вернул некорректный JSON: " + parseError.errorString()
            );

        reply->deleteLater();
        return;
    }

    const QJsonObject object = document.object();

    const QString status = object.value("status").toString();

    if (status != "ok") {
        const QString message =
            object.value("message").toString("Сервер не смог проверить запись.");

        emit checkFailed(imageId, message);
        reply->deleteLater();
        return;
    }

    HomeworkCheckResult result;

    result.success = true;
    result.result = object.value("result").toString();
    result.score = object.value("score").toDouble(0.0);

    result.referenceText =
        object.value("reference_text").toString(context.referenceText);

    result.recognizedText =
        object.value("recognized_text").toString();

    result.feedback =
        object.value("feedback").toString();

    result.audioQualityStatus = context.audioQualityStatus;
    result.audioQualityMessage = context.audioQualityMessage;

    result.rawJson = QString::fromUtf8(responseData);

    emit checkFinished(imageId, result);

    reply->deleteLater();
}

QString HomeworkCheckClient::contentTypeForFile(const QString &audioPath) const
{
    const QString suffix = QFileInfo(audioPath).suffix().toLower();

    if (suffix == "wav") {
        return "audio/wav";
    }

    if (suffix == "mp3") {
        return "audio/mpeg";
    }

    if (suffix == "ogg" || suffix == "oga") {
        return "audio/ogg";
    }

    if (suffix == "webm") {
        return "audio/webm";
    }

    if (suffix == "m4a") {
        return "audio/mp4";
    }

    return "application/octet-stream";
}