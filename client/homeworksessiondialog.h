#ifndef HOMEWORKSESSIONDIALOG_H
#define HOMEWORKSESSIONDIALOG_H

#include <QDialog>
#include <QList>
#include <QtMath>

#include "databasemanager.h"

class QLabel;
class QToolButton;
class QPushButton;
class AudioRecorderHelper;
class HomeworkCheckClient;

class HomeworkSessionDialog : public QDialog
{
    Q_OBJECT

public:
    explicit HomeworkSessionDialog(
        const QString &login,
        const QString &homeworkType,
        QWidget *parent = nullptr
        );

private slots:
    void toggleRecording();
    void showPreviousTask();
    void showNextTask();

    void onRecordingStopped(const QString &audioPath);
    void onCheckFinished(int imageId, const HomeworkCheckResult &result);
    void onCheckFailed(int imageId, const QString &errorMessage);

private:
    QString currentLogin;
    QString currentHomeworkType;

    QList<HomeworkImageData> items;
    int currentIndex = 0;

    QLabel *imageLabel = nullptr;
    QLabel *titleLabel = nullptr;
    QLabel *instructionLabel = nullptr;
    QLabel *statusLabel = nullptr;

    QToolButton *recordButton = nullptr;
    QPushButton *prevButton = nullptr;
    QPushButton *nextButton = nullptr;

    AudioRecorderHelper *recorder = nullptr;
    HomeworkCheckClient *checkClient = nullptr;

    QString currentAudioPath;

    void setupUi();
    void loadItems();
    void showCurrentTask();

    HomeworkImageData currentItem() const;

    QString makeAudioPath() const;
    void setRecordingState(bool recording);
};

#endif // HOMEWORKSESSIONDIALOG_H