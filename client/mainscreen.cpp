#include "mainscreen.h"
#include "ui_mainscreen.h"

// В MainScreen больше не обращаемся напрямую к локальной БД.
// Все данные для главного экрана забираются через серверные функции из Network.
#include "Network.h"

#include <QFrame>
#include <QLabel>
#include <QVBoxLayout>
#include <QLayoutItem>
#include <QtMath>

MainScreen::MainScreen(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::MainScreen)
{
    ui->setupUi(this);

    tasksLayout = ui->tasksContainerLayout;

    tasksLayout->setContentsMargins(12, 12, 12, 12);
    tasksLayout->setSpacing(10);

    // Подписи оставляем здесь, чтобы они не зависели от текста в .ui.
    ui->bestTimeLabel->setText("Лучший результат выполнения задания:");
    ui->speechScoreLabel->setText("Средний прогресс по типам:");

    ui->labelNextLesson->setText("—");
    ui->labelBestTime->setText("—");
    ui->labelSpeechScore->setText("—");
}

MainScreen::~MainScreen()
{
    delete ui;
}

void MainScreen::setCurrentLogin(const QString &login)
{
    currentLogin = login.trimmed();
    loadProgress();
}

void MainScreen::loadProgress()
{
    clearLayout(tasksLayout);

    ui->labelNextLesson->setText("—");
    ui->labelBestTime->setText("—");
    ui->labelSpeechScore->setText("—");

    if (currentLogin.isEmpty()) {
        showMessageCard("Пользователь не выбран.", true);
        tasksLayout->addStretch();
        return;
    }

    // 1) Ближайшее занятие теперь берётся с сервера из таблицы schedule.
    // Функция ищет первое будущее занятие именно для currentLogin.
    QString lessonError;
    const ScheduleItem nextLesson =
        loadNextLessonForUserFromServer(currentLogin, lessonError);

    if (!lessonError.isEmpty()) {
        ui->labelNextLesson->setText("Ошибка загрузки");
        showMessageCard("Не удалось загрузить ближайшее занятие: " + lessonError, true);
    } else if (nextLesson.date.isValid() && !nextLesson.time.trimmed().isEmpty()) {
        ui->labelNextLesson->setText(
            QString("%1 в %2")
                .arg(nextLesson.date.toString("dd.MM.yyyy"))
                .arg(nextLesson.time)
            );
    } else {
        ui->labelNextLesson->setText("Пока не назначено");
    }

    // 2) Прогресс тоже берётся с сервера.
    // Используются серверные homework_attempts + image_files, а не локальная SQLite-база пользователя.
    QString progressError;
    const QList<HomeworkTypeProgress> progress =
        loadUserHomeworkTypeProgressFromServer(currentLogin, progressError);

    if (!progressError.isEmpty()) {
        // Ошибка загрузки прогресса не должна ломать блок "Следующее занятие".
        // Чаще всего здесь бывает timeout от серверного /get_data, особенно если
        // таблица homework_attempts большая или серверная БД отвечает долго.
        showMessageCard(
            "Ближайшее занятие загружено отдельно. "
            "Прогресс домашнего задания сейчас не удалось загрузить: " + progressError,
            false
            );
        tasksLayout->addStretch();
        return;
    }

    if (progress.isEmpty()) {
        showMessageCard("Попыток выполнения домашнего задания пока нет.");
        tasksLayout->addStretch();
        return;
    }

    double globalBest = -1.0;
    double sumBest = 0.0;
    int countedTypes = 0;
    int totalAttempts = 0;

    for (const HomeworkTypeProgress &item : progress) {
        totalAttempts += item.attemptsCount;

        if (item.bestScore >= 0.0) {
            if (globalBest < 0.0 || item.bestScore > globalBest) {
                globalBest = item.bestScore;
            }

            sumBest += item.bestScore;
            countedTypes++;
        }
    }

    ui->labelBestTime->setText(
        globalBest >= 0.0
            ? QString::number(qRound(globalBest * 100)) + "%"
            : "—"
        );

    ui->labelSpeechScore->setText(
        countedTypes > 0
            ? QString::number(qRound((sumBest / countedTypes) * 100)) + "%"
            : "—"
        );

    for (const HomeworkTypeProgress &item : progress) {
        QFrame *card = new QFrame(ui->tasksContainer);
        card->setObjectName("progressCard");

        card->setStyleSheet(
            "QFrame#progressCard {"
            "background-color: #ffffff;"
            "border: 1px solid #d8dde6;"
            "border-radius: 12px;"
            "}"
            );

        QVBoxLayout *cardLayout = new QVBoxLayout(card);
        cardLayout->setContentsMargins(14, 12, 14, 12);
        cardLayout->setSpacing(8);

        QLabel *titleLabel = new QLabel(item.homeworkType, card);
        titleLabel->setWordWrap(true);
        titleLabel->setStyleSheet(
            "font-size: 18px;"
            "font-weight: 700;"
            "color: #0969da;"
            );

        QLabel *attemptsLabel = new QLabel(
            QString("Количество попыток: %1").arg(item.attemptsCount),
            card
            );
        attemptsLabel->setStyleSheet(
            "font-size: 14px;"
            "color: #57606a;"
            );

        const QString bestScoreText = item.bestScore >= 0.0
                                          ? QString::number(qRound(item.bestScore * 100)) + "%"
                                          : "—";

        QLabel *bestLabel = new QLabel(card);
        bestLabel->setWordWrap(true);
        bestLabel->setText(
            QString(
                "Лучший результат: %1\n"
                "Подтип: %2\n"
                "Статус: %3"
                )
                .arg(bestScoreText)
                .arg(item.bestSubtype.isEmpty() ? "—" : item.bestSubtype)
                .arg(item.bestResult.isEmpty() ? "—" : item.bestResult)
            );

        bestLabel->setStyleSheet(
            "QLabel {"
            "background-color: #f6ffed;"
            "border: 1px solid #b7eb8f;"
            "border-radius: 8px;"
            "padding: 8px;"
            "font-size: 14px;"
            "color: #1f2328;"
            "}"
            );

        const QString worstScoreText = item.worstScore >= 0.0
                                           ? QString::number(qRound(item.worstScore * 100)) + "%"
                                           : "—";

        QLabel *worstLabel = new QLabel(card);
        worstLabel->setWordWrap(true);
        worstLabel->setText(
            QString(
                "Самый слабый результат: %1\n"
                "Подтип: %2\n"
                "Статус: %3"
                )
                .arg(worstScoreText)
                .arg(item.worstSubtype.isEmpty() ? "—" : item.worstSubtype)
                .arg(item.worstResult.isEmpty() ? "—" : item.worstResult)
            );

        worstLabel->setStyleSheet(
            "QLabel {"
            "background-color: #fff7e6;"
            "border: 1px solid #ffd591;"
            "border-radius: 8px;"
            "padding: 8px;"
            "font-size: 14px;"
            "color: #1f2328;"
            "}"
            );

        QLabel *lastLabel = new QLabel(
            QString("Последняя попытка: %1")
                .arg(item.lastAttemptDate.isEmpty() ? "—" : item.lastAttemptDate),
            card
            );
        lastLabel->setWordWrap(true);
        lastLabel->setStyleSheet(
            "font-size: 13px;"
            "color: #6b7280;"
            );

        cardLayout->addWidget(titleLabel);
        cardLayout->addWidget(attemptsLabel);
        cardLayout->addWidget(bestLabel);
        cardLayout->addWidget(worstLabel);
        cardLayout->addWidget(lastLabel);

        tasksLayout->addWidget(card);
    }

    QLabel *summaryLabel = new QLabel(
        QString("Всего попыток: %1").arg(totalAttempts),
        ui->tasksContainer
        );
    summaryLabel->setStyleSheet(
        "font-size: 13px;"
        "color: #6b7280;"
        "padding: 4px;"
        );

    tasksLayout->addWidget(summaryLabel);
    tasksLayout->addStretch();
}

void MainScreen::showMessageCard(const QString &text, bool isError)
{
    QLabel *label = new QLabel(text, ui->tasksContainer);
    label->setWordWrap(true);

    if (isError) {
        label->setStyleSheet(
            "QLabel {"
            "color: #b42318;"
            "font-size: 14px;"
            "padding: 10px;"
            "background-color: #fff1f0;"
            "border: 1px solid #ffccc7;"
            "border-radius: 8px;"
            "}"
            );
    } else {
        label->setStyleSheet(
            "QLabel {"
            "color: #6b7280;"
            "font-size: 14px;"
            "padding: 10px;"
            "background-color: #f8fafc;"
            "border: 1px solid #e5e7eb;"
            "border-radius: 8px;"
            "}"
            );
    }

    tasksLayout->addWidget(label);
}

void MainScreen::clearLayout(QLayout *layout)
{
    if (!layout) {
        return;
    }

    while (QLayoutItem *item = layout->takeAt(0)) {
        if (QWidget *widget = item->widget()) {
            delete widget;
        }

        delete item;
    }
}
