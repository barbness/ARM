#ifndef AUDIORECORDERHELPER_H
#define AUDIORECORDERHELPER_H

#include <QObject>
#include <QString>

class QMediaCaptureSession;
class QAudioInput;
class QMediaRecorder;

class AudioRecorderHelper : public QObject
{
    Q_OBJECT

public:
    explicit AudioRecorderHelper(QObject *parent = nullptr);
    ~AudioRecorderHelper();

    bool startRecording(const QString &outputPath, QString &errorMessage);
    void stopRecording();

    bool isRecording() const;
    QString currentOutputPath() const;

signals:
    void recordingStarted();
    void recordingStopped(const QString &audioPath);
    void recordingError(const QString &message);

private:
    QMediaCaptureSession *captureSession = nullptr;
    QAudioInput *audioInput = nullptr;
    QMediaRecorder *mediaRecorder = nullptr;

    QString outputPath;
    bool recording = false;
};

#endif // AUDIORECORDERHELPER_H