#include "profiles.h"
#include "ui_profiles.h"
#include "databasemanager.h"

#include <QDate>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFrame>
#include <QLabel>
#include <QLayoutItem>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QStringList>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QTableWidget>
#include <QHeaderView>
#include <QEventLoop>
#include <QtMath>


namespace {
QString dash()
{
    return QStringLiteral("—");
}

QDate parseBirthDate(const QString& sourceText)
{
    const QString source = sourceText.trimmed();

    if (source.isEmpty() || source == dash()) {
        return QDate();
    }

    const QStringList formats = {
        "dd.MM.yyyy", "d.M.yyyy",
        "yyyy-MM-dd",
        "dd/MM/yyyy", "d/M/yyyy",
        "dd-MM-yyyy", "d-M-yyyy"
    };

    for (const QString& format : formats) {
        const QDate date = QDate::fromString(source, format);
        if (date.isValid()) {
            return date;
        }
    }

    return QDate();
}

QString yearsWord(int years)
{
    const int lastTwo = years % 100;
    const int last = years % 10;

    if (lastTwo >= 11 && lastTwo <= 14) {
        return "лет";
    }
    if (last == 1) {
        return "год";
    }
    if (last >= 2 && last <= 4) {
        return "года";
    }
    return "лет";
}

QLabel* makeTextLabel(const QString& text, bool isQuestion = false)
{
    QLabel* label = new QLabel(text);
    label->setWordWrap(true);
    label->setTextInteractionFlags(Qt::TextSelectableByMouse);

    if (isQuestion) {
        label->setStyleSheet("font-weight: 600; color: #1f2328;");
    } else {
        label->setStyleSheet("color: #3f4650;");
    }

    return label;
}

void addSection(QVBoxLayout* layout, const QString& title)
{
    QLabel* label = makeTextLabel(title, true);
    label->setStyleSheet(
        "font-size: 17px;"
        "font-weight: 700;"
        "color: #1f2328;"
        "margin-top: 14px;"
        "margin-bottom: 4px;"
    );

    layout->addWidget(label);
}

void addRow(QVBoxLayout* layout, const QString& question, const QString& answer)
{
    QWidget* row = new QWidget;
    row->setStyleSheet(
        "QWidget {"
        "background: #ffffff;"
        "border: 1px solid #d8dde6;"
        "border-radius: 10px;"
        "}"
        "QLabel {"
        "border: none;"
        "background: transparent;"
        "}"
    );

    QVBoxLayout* rowLayout = new QVBoxLayout(row);
    rowLayout->setContentsMargins(12, 10, 12, 10);
    rowLayout->setSpacing(5);

    rowLayout->addWidget(makeTextLabel(question, true));
    rowLayout->addWidget(makeTextLabel(answer.trimmed().isEmpty() ? dash() : answer));

    layout->addWidget(row);
}
} // namespace

Profiles::Profiles(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::Profiles)
{
    ui->setupUi(this);
    loadProfiles();
}

Profiles::~Profiles()
{
    delete ui;
}

void Profiles::loadProfiles()
{
    clearLayout(ui->profilesListLayout);

    QString errorMessage;
    const QList<ProfileListItem> profiles =
        databasemanager::getProfilesList(errorMessage);

    if (!errorMessage.isEmpty()) {
        QMessageBox::warning(this, "Ошибка", errorMessage);
    }

    if (profiles.isEmpty()) {
        QLabel *emptyLabel = new QLabel("Профили пока не добавлены", ui->profilesListContainer);
        emptyLabel->setObjectName("emptyProfilesLabel");
        emptyLabel->setAlignment(Qt::AlignCenter);
        emptyLabel->setWordWrap(true);
        ui->profilesListLayout->addWidget(emptyLabel);
        ui->profilesListLayout->addStretch();
        return;
    }

    for (const ProfileListItem &profile : profiles) {
        ui->profilesListLayout->addWidget(createProfileCard(profile));
    }

    ui->profilesListLayout->addStretch();
}

void Profiles::showProfileForm(const ProfileListItem &profile){
    QString errorMessage;
    UserFormData formData;

    if (!databasemanager::getUserFormById(profile.formId, formData, errorMessage)){
        QMessageBox::warning(this, "Анкета", errorMessage.isEmpty() ? "Не удалось загрузить анкету." : errorMessage);
        return;
    }

    const QString birthFeatures = listToText(formData.birthFeatures);
    const QString somaticFeatures = listToText(formData.somaticFeatures);
    const QString familyAttitude = listToText(formData.attitudeOfFamilyMembers);

    QDialog* dialog = new QDialog(this);
    dialog->setWindowTitle("Анкета пользователя");
    dialog->resize(760, 700);

    QVBoxLayout* dialogLayout = new QVBoxLayout(dialog);
    dialogLayout->setContentsMargins(12, 12, 12, 12);
    dialogLayout->setSpacing(10);

    QScrollArea* scrollArea = new QScrollArea(dialog);
    scrollArea->setWidgetResizable(true);
    scrollArea->setFrameShape(QFrame::NoFrame);

    QWidget* content = new QWidget(scrollArea);
    content->setStyleSheet("background-color: #f4f6f8;");

    QVBoxLayout* contentLayout = new QVBoxLayout(content);
    contentLayout->setContentsMargins(8, 8, 8, 8);
    contentLayout->setSpacing(9);

    addSection(contentLayout, "Основная информация");
    addRow(contentLayout, "ФИО родителя", formData.parentFullName);
    addRow(contentLayout, "ФИО ребенка", formData.childFullName);
    addRow(contentLayout, "Дата рождения ребенка", formData.childBirthDate);
    addRow(contentLayout, "Возраст ребенка", childAgeText(formData.childBirthDate));
    addRow(contentLayout, "Вес ребенка", formData.childWeight);
    addRow(contentLayout, "Рост ребенка", formData.childHeight);

    addSection(contentLayout, "Причина обращения и анамнез");
    addRow(contentLayout,
           "Что послужило поводом для обращения? Какие особенности развития, поведения, формирования навыков вызывают беспокойство?",
           formData.reason);
    addRow(contentLayout,
           "Семейный анамнез: речевые проблемы у родителей / близких родственников",
           formData.familyAnamnesis);
    addRow(contentLayout,
           "Особенности родов / беременности",
           birthFeatures);
    addRow(contentLayout,
           "От какой по счету беременности ребенок? На какой неделе родился?",
           formData.whatPregnancy);
    addRow(contentLayout,
           "Заболевания во время беременности",
           formData.sickWhilePregnancy);
    addRow(contentLayout,
           "Смещение шейных позвонков — какие методы применяли для исправления?",
           formData.displacementOfTheCervicalVertebrae);
    addRow(contentLayout,
           "Диагноз, выставленный после родов",
           formData.diagnosisAfterBirth);
    addRow(contentLayout,
           "Баллы по шкале Апгар",
           formData.agpar == 0 ? QString() : QString::number(formData.agpar));

    addSection(contentLayout, "Раннее развитие и здоровье");
    addRow(contentLayout, "Сон, аппетит", formData.qualitySleepAppetite);
    addRow(contentLayout, "Болел ли ковидом", formData.covid);
    addRow(contentLayout,
           "До какого возраста ребенок сосал соску / грудь / бутылку? Использует ли что-то сейчас?",
           formData.ageOfSosaniya);
    addRow(contentLayout,
           "Соматические заболевания",
           formData.somaticIllnesses);
    addRow(contentLayout,
           "Мозговые заболевания, травмы головы",
           formData.brainInjuries);
    addRow(contentLayout,
           "Были ли частые поперхивания во время кормления и срыгивания?",
           formData.poperhivaniya);
    addRow(contentLayout,
           "Ползал ли ребенок? Ползал ли как «раненый солдат»?",
           formData.crawling);
    addRow(contentLayout,
           "Проводился ли специальный массаж? Для каких целей?",
           formData.specMassage);
    addRow(contentLayout, "В каком возрасте ребенок сел?", formData.ageOfSitting);
    addRow(contentLayout, "В каком возрасте ребенок пошел?", formData.ageOfWalking);
    addRow(contentLayout,
           "Насколько ярко проявлялись «агу», «гу» и т. д.?",
           formData.brightnessOfSyllables);
    addRow(contentLayout,
           "В каком возрасте появился лепет («ба», «па», «ма»)?",
           formData.ageOfBabbling);
    addRow(contentLayout, "В каком возрасте появилась фраза?", formData.ageOfPhrase);
    addRow(contentLayout, "Делались ли прививки?", formData.vaccinations);
    addRow(contentLayout,
           "Были ли недомогания или судороги, сопровождающиеся высокой температурой? В каком возрасте?",
           formData.malaiseAndCramps);
    addRow(contentLayout,
           "Наличие у ребенка хронических заболеваний",
           somaticFeatures);

    addSection(contentLayout, "Речь, поведение и коммуникация");
    addRow(contentLayout,
           "Какие слова / звукоподражания / фразы есть на данный момент?",
           formData.wordsSyllablesForNow);
    addRow(contentLayout, "Как ребенок выражает просьбы?", formData.asks);
    addRow(contentLayout, "Ведущая рука", formData.mainHand);
    addRow(contentLayout, "Как ребенок ведет себя в новых местах?", formData.newPlacesBehaviour);
    addRow(contentLayout,
           "Как ребенок общается в семье или с хорошо знакомыми людьми?",
           formData.familyTalking);
    addRow(contentLayout,
           "Есть ли в поведении ребенка особенности, отличающие его от сверстников?",
           formData.peculiarities);
    addRow(contentLayout,
           "Наблюдался ли ребенок у специалистов и по какому поводу?",
           formData.specialists);
    addRow(contentLayout,
           "Отношение членов семьи к трудностям ребенка",
           familyAttitude);

    addSection(contentLayout, "Бытовые навыки и игры");
    addRow(contentLayout,
           "Доступны ли ребенку гаджеты? Сколько времени в день?",
           formData.technologies);
    addRow(contentLayout,
           "Умеет ли ребенок кататься на самокате / велосипеде / беговеле?",
           formData.bicycleRiding);
    addRow(contentLayout, "Любит ли кататься на горках?", formData.rollerCoaster);
    addRow(contentLayout, "Любимые игры ребенка или игрушки", formData.favGames);
    addRow(contentLayout,
           "С кем и как ребенок предпочитает играть: в одиночестве или в коллективе детей?",
           formData.playAloneOrInCompany);
    addRow(contentLayout,
           "Умеет ли ребенок прыгать на двух ногах?",
           formData.jumping);
    addRow(contentLayout,
           "Проблематично ли одеть или раздеть ребенка?",
           formData.problemWithDressing);
    addRow(contentLayout,
           "Сформированы ли навыки самообслуживания?",
           formData.selfService);
    addRow(contentLayout,
           "Присутствует ли пищевая избирательность?",
           formData.foodChoosing);
    addRow(contentLayout, "Как спит ребенок?", formData.howSleeps);
    addRow(contentLayout,
           "Есть ли инстинкт самосохранения?",
           formData.instinctOfSelfPreservation);

    contentLayout->addStretch();
    scrollArea->setWidget(content);
    dialogLayout->addWidget(scrollArea);

    QDialogButtonBox* buttons = new QDialogButtonBox(QDialogButtonBox::Close, dialog);
    connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::reject);
    dialogLayout->addWidget(buttons);

    dialog->exec();
    dialog->deleteLater();
}

void Profiles::clearLayout(QLayout *layout)
{
    if (!layout) {
        return;
    }

    while (QLayoutItem *item = layout->takeAt(0)) {
        if (QWidget *widget = item->widget()) {
            widget->deleteLater();
        }

        if (QLayout *childLayout = item->layout()) {
            clearLayout(childLayout);
            delete childLayout;
        }

        delete item;
    }
}

QString Profiles::dashIfEmpty(const QString &value) const
{
    const QString trimmed = value.trimmed();
    return trimmed.isEmpty() ? dash() : trimmed;
}

QString Profiles::listToText(const QStringList &values) const
{
    QStringList cleaned;

    for (const QString &value : values) {
        const QString trimmed = value.trimmed();
        if (!trimmed.isEmpty()) {
            cleaned.append(trimmed);
        }
    }

    return cleaned.isEmpty() ? dash() : cleaned.join(", ");
}

QString Profiles::childAgeText(const QString &birthDateText) const
{
    const QDate birthDate = parseBirthDate(birthDateText);
    const QDate today = QDate::currentDate();

    if (!birthDate.isValid() || birthDate > today) {
        return dash();
    }

    int years = today.year() - birthDate.year();
    if (today < birthDate.addYears(years)) {
        --years;
    }

    if (years <= 0) {
        return "меньше года";
    }

    return QString::number(years) + " " + yearsWord(years);
}

QWidget *Profiles::createProfileCard(const ProfileListItem &profile)
{
    QFrame *card = new QFrame(ui->profilesListContainer);
    card->setObjectName("profileCard");

    card->setStyleSheet(
        "QFrame#profileCard {"
        "   background-color: #ffffff;"
        "   border: 1px solid #d8dde6;"
        "   border-radius: 14px;"
        "}"
    );

    QVBoxLayout *layout = new QVBoxLayout(card);
    layout->setContentsMargins(14, 12, 14, 14);
    layout->setSpacing(10);

    QHBoxLayout *headerLayout = new QHBoxLayout();

    QLabel *nameLabel = new QLabel(dashIfEmpty(profile.childFullName), card);
    nameLabel->setWordWrap(true);
    nameLabel->setStyleSheet(
        "font-size: 18px;"
        "font-weight: 700;"
        "color: #1f2328;"
    );

    QPushButton *formButton = new QPushButton("Анкета", card);
    formButton->setCursor(Qt::PointingHandCursor);

    connect(formButton, &QPushButton::clicked, this, [this, profile]() {
        showProfileForm(profile);
    });

    headerLayout->addWidget(nameLabel);
    headerLayout->addStretch();
    headerLayout->addWidget(formButton);

    layout->addLayout(headerLayout);

    layout->addWidget(createAttachedTypesBlock(profile));
    layout->addWidget(createShortProgressBlock(profile));

    QPushButton *showAllButton = new QPushButton("Посмотреть всё", card);
    showAllButton->setCursor(Qt::PointingHandCursor);

    connect(showAllButton, &QPushButton::clicked, this, [this, profile]() {
        openFullProgressDialog(profile);
    });

    layout->addWidget(showAllButton);

    return card;
}

QWidget *Profiles::createAttachedTypesBlock(const ProfileListItem &profile)
{
    QFrame *block = new QFrame(ui->profilesListContainer);
    block->setStyleSheet(
        "QFrame {"
        "   background-color: #f8fafc;"
        "   border: 1px solid #e5e7eb;"
        "   border-radius: 10px;"
        "}"
    );

    QVBoxLayout *layout = new QVBoxLayout(block);
    layout->setContentsMargins(10, 8, 10, 10);
    layout->setSpacing(6);

    QLabel *title = new QLabel("Домашние задания:", block);
    title->setStyleSheet("font-weight: 600;");
    layout->addWidget(title);

    QString errorMessage;
    QStringList types =
        databasemanager::getUserHomeworkTypes(profile.login, errorMessage);

    if (!errorMessage.isEmpty()) {
        layout->addWidget(new QLabel(errorMessage, block));
        return block;
    }

    if (types.isEmpty()) {
        QLabel *empty = new QLabel("Типы заданий не прикреплены", block);
        empty->setStyleSheet("color: #6b7280;");
        layout->addWidget(empty);
        return block;
    }

    for (const QString &type : types) {
        QHBoxLayout *row = new QHBoxLayout();

        QLabel *typeLabel = new QLabel(type, block);
        typeLabel->setWordWrap(true);

        QPushButton *detachButton = new QPushButton("Открепить", block);
        detachButton->setCursor(Qt::PointingHandCursor);

        connect(detachButton, &QPushButton::clicked, this, [this, profile, type]() {
            QString errorMessage;

            if (!databasemanager::detachHomeworkTypeFromUser(
                    profile.login,
                    type,
                    errorMessage
                )) {
                QMessageBox::warning(this, "Ошибка", errorMessage);
                return;
            }

            loadProfiles();
        });

        row->addWidget(typeLabel);
        row->addStretch();
        row->addWidget(detachButton);

        layout->addLayout(row);
    }

    return block;
}

QWidget *Profiles::createShortProgressBlock(const ProfileListItem &profile)
{
    QFrame *block = new QFrame(ui->profilesListContainer);
    block->setStyleSheet(
        "QFrame {"
        "   background-color: #ffffff;"
        "   border: 1px solid #e5e7eb;"
        "   border-radius: 10px;"
        "}"
    );

    QVBoxLayout *layout = new QVBoxLayout(block);
    layout->setContentsMargins(10, 8, 10, 10);
    layout->setSpacing(6);

    QLabel *title = new QLabel("Краткий прогресс:", block);
    title->setStyleSheet("font-weight: 600;");
    layout->addWidget(title);

    QString errorMessage;
    QList<HomeworkTypeProgress> progress =
        databasemanager::getUserHomeworkTypeProgress(profile.login, errorMessage);

    if (!errorMessage.isEmpty()) {
        layout->addWidget(new QLabel(errorMessage, block));
        return block;
    }

    if (progress.isEmpty()) {
        QLabel *empty = new QLabel("Попыток пока нет", block);
        empty->setStyleSheet("color: #6b7280;");
        layout->addWidget(empty);
        return block;
    }

    for (const HomeworkTypeProgress &item : progress) {
        const QString text = QString(
            "%1\n"
            "Лучший: %2% — %3, «%4»\n"
            "Худший: %5% — %6, «%7»\n"
            "Попыток: %8"
        )
            .arg(item.homeworkType)
            .arg(qRound(item.bestScore * 100))
            .arg(item.bestSubtype.isEmpty() ? "—" : item.bestSubtype)
            .arg(item.bestReferenceText.isEmpty() ? "—" : item.bestReferenceText)
            .arg(qRound(item.worstScore * 100))
            .arg(item.worstSubtype.isEmpty() ? "—" : item.worstSubtype)
            .arg(item.worstReferenceText.isEmpty() ? "—" : item.worstReferenceText)
            .arg(item.attemptsCount);

        QLabel *label = new QLabel(text, block);
        label->setWordWrap(true);
        label->setStyleSheet(
            "QLabel {"
            "   background-color: #f8fafc;"
            "   border: 1px solid #edf0f4;"
            "   border-radius: 8px;"
            "   padding: 8px;"
            "}"
        );

        layout->addWidget(label);
    }

    return block;
}

void Profiles::openFullProgressDialog(const ProfileListItem &profile)
{
    QString errorMessage;
    QList<HomeworkAttemptData> attempts = databasemanager::getUserHomeworkAttempts(profile.login, errorMessage);

    if (!errorMessage.isEmpty()) {
        QMessageBox::warning(this, "Ошибка", errorMessage);
        return;
    }

    QDialog dialog(this);
    dialog.setWindowTitle("Полная оценка работы: " + dashIfEmpty(profile.childFullName));
    dialog.resize(1000, 600);

    QVBoxLayout *layout = new QVBoxLayout(&dialog);

    QTableWidget *table = new QTableWidget(&dialog);
    table->setColumnCount(9);

    table->setHorizontalHeaderLabels({
        "Дата",
        "Тип",
        "Подтип",
        "Файл",
        "Ожидалось",
        "Распознано",
        "Результат",
        "Оценка",
        "Комментарий"
    });

    table->setRowCount(attempts.size());

    for (int row = 0; row < attempts.size(); ++row) {
        const HomeworkAttemptData &item = attempts[row];

        table->setItem(row, 0, new QTableWidgetItem(item.createdAt));
        table->setItem(row, 1, new QTableWidgetItem(item.homeworkType));
        table->setItem(row, 2, new QTableWidgetItem(item.homeworkSubtype));
        table->setItem(row, 3, new QTableWidgetItem(item.fileName));
        table->setItem(row, 4, new QTableWidgetItem(item.referenceText));
        table->setItem(row, 5, new QTableWidgetItem(item.recognizedText));
        table->setItem(row, 6, new QTableWidgetItem(item.result));
        table->setItem(row, 7, new QTableWidgetItem(QString::number(qRound(item.score * 100)) + "%"));
        table->setItem(row, 8, new QTableWidgetItem(item.feedback));
    }

    table->horizontalHeader()->setStretchLastSection(true);
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);

    layout->addWidget(table);

    QDialogButtonBox *buttons =
        new QDialogButtonBox(QDialogButtonBox::Close, &dialog);

    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

    layout->addWidget(buttons);

    dialog.exec();
}