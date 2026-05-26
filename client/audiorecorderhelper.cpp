#include "audiorecorderhelper.h"

#include <QAudioInput>
#include <QDir>
#include <QFileInfo>
#include <QMediaCaptureSession>
#include <QMediaRecorder>
#include <QUrl>

AudioRecorderHelper::AudioRecorderHelper(QObject *parent)
    : QObject(parent)
{
    captureSession = new QMediaCaptureSession(this);
    audioInput = new QAudioInput(this);
    mediaRecorder = new QMediaRecorder(this);

    captureSession->setAudioInput(audioInput);
    captureSession->setRecorder(mediaRecorder);

    connect(mediaRecorder,
            &QMediaRecorder::recorderStateChanged,
            this,
            [this](QMediaRecorder::RecorderState state) {
                if (state == QMediaRecorder::RecordingState) {
                    recording = true;
                    return;
                }

                if (state == QMediaRecorder::StoppedState && recording) {
                    recording = false;
                    emit recordingStopped(outputPath);
                }
            });

    connect(mediaRecorder,
            &QMediaRecorder::errorOccurred,
            this,
            [this](QMediaRecorder::Error error, const QString &errorString) {
                if (error == QMediaRecorder::NoError) {
                    return;
                }

                recording = false;

                QString message = errorString.trimmed();

                if (message.isEmpty()) {
                    message = "Неизвестная ошибка записи аудио.";
                }

                emit recordingError(message);
            });
}

AudioRecorderHelper::~AudioRecorderHelper() = default;

bool AudioRecorderHelper::startRecording(
    const QString &outputPath,
    QString &errorMessage
    ) {
    if (recording) {
        errorMessage = "Запись уже идёт.";
        return false;
    }

    if (outputPath.trimmed().isEmpty()) {
        errorMessage = "Не указан путь для сохранения записи.";
        return false;
    }

    QFileInfo fileInfo(outputPath);
    QDir dir = fileInfo.absoluteDir();

    if (!dir.exists()) {
        if (!dir.mkpath(".")) {
            errorMessage = "Не удалось создать папку для аудиозаписей.";
            return false;
        }
    }

    this->outputPath = outputPath;

    mediaRecorder->setOutputLocation(QUrl::fromLocalFile(outputPath));

    // Ставим true сразу, чтобы повторное нажатие на кнопку могло остановить запись,
    // даже если QMediaRecorder ещё не успел прислать RecordingState.
    recording = true;

    mediaRecorder->record();

    emit recordingStarted();

    return true;
}

void AudioRecorderHelper::stopRecording()
{
    if (!recording) {
        return;
    }

    mediaRecorder->stop();
}

bool AudioRecorderHelper::isRecording() const
{
    return recording;
}

QString AudioRecorderHelper::currentOutputPath() const
{
    return outputPath;
}