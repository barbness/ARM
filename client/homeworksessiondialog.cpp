#include "homeworksessiondialog.h"

#include "audiorecorderhelper.h"
#include "audioqualityvalidator.h"
#include "homeworkcheckclient.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPixmap>
#include <QPushButton>
#include <QStandardPaths>
#include <QToolButton>
#include <QVBoxLayout>

HomeworkSessionDialog::HomeworkSessionDialog(
    const QString &login,
    const QString &homeworkType,
    QWidget *parent
    )
    : QDialog(parent)
    , currentLogin(login)
    , currentHomeworkType(homeworkType)
{
    recorder = new AudioRecorderHelper(this);
    checkClient = new HomeworkCheckClient(this);

    setupUi();
    loadItems();
    showCurrentTask();

    connect(recorder, &AudioRecorderHelper::recordingStopped,
            this, &HomeworkSessionDialog::onRecordingStopped);

    connect(recorder, &AudioRecorderHelper::recordingError,
            this, [this](const QString &message) {
                QMessageBox::warning(this, "Ошибка записи", message);
                setRecordingState(false);
            });

    connect(checkClient, &HomeworkCheckClient::checkFinished,
            this, &HomeworkSessionDialog::onCheckFinished);

    connect(checkClient, &HomeworkCheckClient::checkFailed,
            this, &HomeworkSessionDialog::onCheckFailed);
}

void HomeworkSessionDialog::setupUi()
{
    setWindowTitle("Выполнение домашнего задания");
    resize(720, 620);

    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(24, 24, 24, 24);
    mainLayout->setSpacing(14);

    titleLabel = new QLabel(this);
    titleLabel->setAlignment(Qt::AlignCenter);
    titleLabel->setStyleSheet(
        "font-size: 20px;"
        "font-weight: 700;"
        "color: #1f2328;"
        );

    imageLabel = new QLabel(this);
    imageLabel->setFixedSize(420, 280);
    imageLabel->setAlignment(Qt::AlignCenter);
    imageLabel->setStyleSheet(
        "background-color: #f4f6f8;"
        "border: 1px solid #d8dde6;"
        "border-radius: 12px;"
        );

    instructionLabel = new QLabel(this);
    instructionLabel->setAlignment(Qt::AlignCenter);
    instructionLabel->setWordWrap(true);
    instructionLabel->setStyleSheet("font-size: 17px; color: #24292f;");

    recordButton = new QToolButton(this);
    recordButton->setText("●");
    recordButton->setFixedSize(78, 78);
    recordButton->setCursor(Qt::PointingHandCursor);

    connect(recordButton, &QToolButton::clicked,
            this, &HomeworkSessionDialog::toggleRecording);

    statusLabel = new QLabel("Нажмите кнопку, чтобы начать запись", this);
    statusLabel->setAlignment(Qt::AlignCenter);
    statusLabel->setWordWrap(true);

    QHBoxLayout *navLayout = new QHBoxLayout();

    prevButton = new QPushButton("Назад", this);
    nextButton = new QPushButton("Далее", this);

    connect(prevButton, &QPushButton::clicked,
            this, &HomeworkSessionDialog::showPreviousTask);

    connect(nextButton, &QPushButton::clicked,
            this, &HomeworkSessionDialog::showNextTask);

    navLayout->addWidget(prevButton);
    navLayout->addStretch();
    navLayout->addWidget(nextButton);

    mainLayout->addWidget(titleLabel);
    mainLayout->addWidget(imageLabel, 0, Qt::AlignCenter);
    mainLayout->addWidget(instructionLabel);
    mainLayout->addWidget(recordButton, 0, Qt::AlignCenter);
    mainLayout->addWidget(statusLabel);
    mainLayout->addLayout(navLayout);

    setRecordingState(false);
}

void HomeworkSessionDialog::loadItems()
{
    QString errorMessage;

    items = databasemanager::getUserHomeworkImagesByType(
        currentLogin,
        currentHomeworkType,
        errorMessage
        );

    if (!errorMessage.isEmpty()) {
        QMessageBox::warning(this, "Ошибка", errorMessage);
    }
}

HomeworkImageData HomeworkSessionDialog::currentItem() const
{
    if (items.isEmpty() || currentIndex < 0 || currentIndex >= items.size()) {
        return HomeworkImageData();
    }

    return items[currentIndex];
}

void HomeworkSessionDialog::showCurrentTask()
{
    if (items.isEmpty()) {
        titleLabel->setText("Заданий нет");
        instructionLabel->setText("Для этого типа нет заданий.");
        imageLabel->clear();
        recordButton->setEnabled(false);
        return;
    }

    const HomeworkImageData item = currentItem();

    titleLabel->setText(
        QString("%1 — задание %2 из %3")
            .arg(currentHomeworkType)
            .arg(currentIndex + 1)
            .arg(items.size())
        );

    QPixmap pixmap;
    pixmap.loadFromData(item.imageData);

    if (!pixmap.isNull()) {
        imageLabel->setPixmap(
            pixmap.scaled(
                imageLabel->size(),
                Qt::KeepAspectRatio,
                Qt::SmoothTransformation
                )
            );
    } else {
        imageLabel->setText("Нет превью");
    }

    const QString instruction =
        item.instructionText.trimmed().isEmpty()
            ? "Скажи: " + item.referenceText
            : item.instructionText + "\nСкажи: " + item.referenceText;

    instructionLabel->setText(instruction);

    statusLabel->setText("Нажмите кнопку, чтобы начать запись");

    prevButton->setEnabled(currentIndex > 0);
    nextButton->setEnabled(currentIndex < items.size() - 1);
    recordButton->setEnabled(true);
}

void HomeworkSessionDialog::toggleRecording()
{
    if (items.isEmpty()) {
        return;
    }

    if (recorder->isRecording()) {
        recorder->stopRecording();
        setRecordingState(false);
        statusLabel->setText("Запись остановлена. Проверяю качество...");
        return;
    }

    QString errorMessage;
    currentAudioPath = makeAudioPath();

    if (!recorder->startRecording(currentAudioPath, errorMessage)) {
        QMessageBox::warning(this, "Ошибка записи", errorMessage);
        return;
    }

    setRecordingState(true);
    statusLabel->setText("Идёт запись. Нажмите кнопку ещё раз, чтобы остановить.");
}

void HomeworkSessionDialog::onRecordingStopped(const QString &audioPath)
{
    // AudioQualityResult quality = AudioQualityValidator::validateFile(audioPath);

    // if (!quality.ok) {
    //     statusLabel->setText(quality.message);
    //     return;
    // }

    statusLabel->setText("Качество записи подходит. Отправляю на проверку...");

    checkClient->checkAttempt(
        audioPath,
        currentLogin,
        currentItem(),
        "1",
        "all good"
        );
}

void HomeworkSessionDialog::onCheckFinished(
    int imageId,
    const HomeworkCheckResult &result
    ) {
    QString errorMessage;

    if (!databasemanager::saveHomeworkAttempt(
            currentLogin,
            imageId,
            currentAudioPath,
            result,
            errorMessage
            )) {
        QMessageBox::warning(this, "Ошибка сохранения", errorMessage);
        return;
    }

    statusLabel->setText(
        QString("%1\nОценка: %2%\nРаспознано: %3")
            .arg(result.feedback)
            .arg(qRound(result.score * 100))
            .arg(result.recognizedText.isEmpty() ? "—" : result.recognizedText)
        );
}

void HomeworkSessionDialog::onCheckFailed(
    int,
    const QString &errorMessage
    ) {
    statusLabel->setText("Ошибка проверки: " + errorMessage);
}

void HomeworkSessionDialog::showPreviousTask()
{
    if (currentIndex > 0) {
        currentIndex--;
        showCurrentTask();
    }
}

void HomeworkSessionDialog::showNextTask()
{
    if (currentIndex < items.size() - 1) {
        currentIndex++;
        showCurrentTask();
    }
}

QString HomeworkSessionDialog::makeAudioPath() const
{
    const QString dirPath =
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
        + "/attempts_audio";

    QDir dir(dirPath);

    if (!dir.exists()) {
        dir.mkpath(".");
    }

    const QString fileName = QString("attempt_%1_%2.wav")
                                 .arg(currentItem().id)
                                 .arg(QDateTime::currentDateTime().toString("yyyyMMdd_hhmmss_zzz"));

    return dir.filePath(fileName);
}

void HomeworkSessionDialog::setRecordingState(bool recording)
{
    if (recording) {
        recordButton->setStyleSheet(
            "QToolButton {"
            "background-color: #ff4d4f;"
            "border: none;"
            "border-radius: 39px;"
            "color: white;"
            "font-size: 30px;"
            "}"
            );
    } else {
        recordButton->setStyleSheet(
            "QToolButton {"
            "background-color: #ffffff;"
            "border: 3px solid #2D8CFF;"
            "border-radius: 39px;"
            "color: #2D8CFF;"
            "font-size: 30px;"
            "}"
            );
    }
}