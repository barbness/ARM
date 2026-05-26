#include "profilescreen.h"

#if __has_include("ui_profilescreen.h")
#include "ui_profilescreen.h"
#elif __has_include("ui_profile.h")
#include "ui_profile.h"
#else
#error "Не найден ui_profilescreen.h или ui_profile.h. Проверьте имя .ui файла."
#endif

#include "databasemanager.h"

#include <QDate>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFrame>
#include <QLabel>
#include <QMap>
#include <QMessageBox>
#include <QScrollArea>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlRecord>
#include <QStringList>
#include <QVariant>
#include <QVBoxLayout>
#include <QWidget>

namespace {
constexpr const char* kDash = "—";

struct QuestionnaireRecord {
    int formId = -1;
    QMap<QString, QString> values;
};

QString dash()
{
    return QString::fromUtf8(kDash);
}

QString valueOrDash(const QVariant& value)
{
    if (!value.isValid() || value.isNull()) {
        return dash();
    }

    const QString text = value.toString().trimmed();
    return text.isEmpty() ? dash() : text;
}

QString listOrDash(const QStringList& values)
{
    QStringList cleaned;

    for (const QString& value : values) {
        const QString text = value.trimmed();
        if (!text.isEmpty()) {
            cleaned << text;
        }
    }

    return cleaned.isEmpty() ? dash() : cleaned.join(", ");
}

QString field(const QuestionnaireRecord& record, const QString& fieldName)
{
    return record.values.value(fieldName, dash());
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

QString childAgeText(const QString& birthDateText)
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

bool ensureDatabaseOpened(QString& errorMessage)
{
    if (!QSqlDatabase::contains("qt_sql_default_connection")) {
        return databasemanager::initDatabase(errorMessage);
    }

    QSqlDatabase db = QSqlDatabase::database("qt_sql_default_connection");

    if (!db.isOpen() && !db.open()) {
        errorMessage = "Не удалось открыть базу данных: " + db.lastError().text();
        return false;
    }

    return true;
}

bool loadLatestQuestionnaire(const QString& login,
                             QuestionnaireRecord& record,
                             QString& errorMessage)
{
    if (login.trimmed().isEmpty()) {
        errorMessage = "Не задан логин текущего пользователя.";
        return false;
    }

    if (!ensureDatabaseOpened(errorMessage)) {
        return false;
    }

    QSqlQuery query;
    query.prepare(
        "SELECT uf.* "
        "FROM user_forms uf "
        "JOIN users u ON u.id = uf.user_id "
        "WHERE u.login = :login "
        "ORDER BY datetime(uf.created_at) DESC, uf.id DESC "
        "LIMIT 1"
    );
    query.bindValue(":login", login);

    if (!query.exec()) {
        errorMessage = "Ошибка загрузки анкеты: " + query.lastError().text();
        return false;
    }

    if (!query.next()) {
        errorMessage = "Анкета пользователя не найдена.";
        return false;
    }

    const QSqlRecord sqlRecord = query.record();
    for (int i = 0; i < sqlRecord.count(); ++i) {
        record.values.insert(sqlRecord.fieldName(i), valueOrDash(query.value(i)));
    }

    record.formId = field(record, "id").toInt();
    return true;
}

QString loadMultipleAnswers(int formId,
                            const QString& questionKey,
                            QString& errorMessage)
{
    if (formId <= 0) {
        return dash();
    }

    QSqlQuery query;
    query.prepare(
        "SELECT answer_text "
        "FROM form_multiple_answers "
        "WHERE form_id = :form_id AND question_key = :question_key "
        "ORDER BY id"
    );
    query.bindValue(":form_id", formId);
    query.bindValue(":question_key", questionKey);

    if (!query.exec()) {
        errorMessage = "Ошибка загрузки множественных ответов: " + query.lastError().text();
        return dash();
    }

    QStringList answers;
    while (query.next()) {
        answers << query.value(0).toString();
    }

    return listOrDash(answers);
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
        "QLabel { border: none; background: transparent; }"
    );

    QVBoxLayout* rowLayout = new QVBoxLayout(row);
    rowLayout->setContentsMargins(12, 10, 12, 10);
    rowLayout->setSpacing(5);

    rowLayout->addWidget(makeTextLabel(question, true));
    rowLayout->addWidget(makeTextLabel(answer.trimmed().isEmpty() ? dash() : answer));

    layout->addWidget(row);
}
} // namespace

ProfileScreen::ProfileScreen(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::ProfileScreen)
{
    ui->setupUi(this);

    // Пока пользователь не передан через setCurrentLogin(), показываем только прочерки.
    // Здесь специально нет надписей "ФИО родителя" и "ФИО ребенка".
    ui->parentFullNameLabel->setText(dash());
    ui->childInfoLabel->setText(dash() + ", возраст: " + dash());
    ui->lastLessonValueLabel->setText(dash());
    ui->btnViewQuestionnaire->setEnabled(false);
}

ProfileScreen::~ProfileScreen()
{
    delete ui;
}

void ProfileScreen::setCurrentLogin(const QString& login)
{
    currentLogin = login;
    loadProfileFromDatabase();
}

void ProfileScreen::loadProfileFromDatabase()
{
    QuestionnaireRecord record;
    QString errorMessage;

    if (!loadLatestQuestionnaire(currentLogin, record, errorMessage)) {
        // Здесь тоже нет подписей "ФИО родителя" и "ФИО ребенка".
        ui->parentFullNameLabel->setText(dash());
        ui->childInfoLabel->setText(dash() + ", возраст: " + dash());
        ui->lastLessonValueLabel->setText(dash());
        ui->btnViewQuestionnaire->setEnabled(false);
        ui->btnViewQuestionnaire->setToolTip(errorMessage);
        return;
    }

    const QString parentFullName = field(record, "parent_full_name");
    const QString childFullName = field(record, "child_full_name");
    const QString age = childAgeText(field(record, "child_birth_date"));

    // Исправленное отображение:
    // было: "ФИО родителя: ..."
    // стало: просто ФИО родителя.
    ui->parentFullNameLabel->setText(parentFullName);

    // было: "ФИО ребенка: ..., возраст: ..."
    // стало: просто ФИО ребенка + возраст.
    ui->childInfoLabel->setText(childFullName + ", возраст: " + age);

    // В текущей схеме БД нет таблицы занятий, поэтому дата последнего занятия не заполняется.
    ui->lastLessonValueLabel->setText(dash());

    ui->btnViewQuestionnaire->setEnabled(true);
    ui->btnViewQuestionnaire->setToolTip(QString());
}

void ProfileScreen::on_btnViewQuestionnaire_clicked()
{
    QuestionnaireRecord record;
    QString errorMessage;

    if (!loadLatestQuestionnaire(currentLogin, record, errorMessage)) {
        QMessageBox::warning(this, "Анкета", errorMessage);
        return;
    }

    const QString birthFeatures = loadMultipleAnswers(record.formId,
                                                      "birth_features",
                                                      errorMessage);
    const QString somaticFeatures = loadMultipleAnswers(record.formId,
                                                        "somatic_features",
                                                        errorMessage);
    const QString familyAttitude = loadMultipleAnswers(record.formId,
                                                       "attitude_of_family_members",
                                                       errorMessage);

    if (!errorMessage.isEmpty()) {
        QMessageBox::warning(this, "Анкета", errorMessage);
        return;
    }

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
    QVBoxLayout* contentLayout = new QVBoxLayout(content);
    contentLayout->setContentsMargins(8, 8, 8, 8);
    contentLayout->setSpacing(9);

    addSection(contentLayout, "Основная информация");
    addRow(contentLayout, "ФИО родителя", field(record, "parent_full_name"));
    addRow(contentLayout, "ФИО ребенка", field(record, "child_full_name"));
    addRow(contentLayout, "Дата рождения ребенка", field(record, "child_birth_date"));
    addRow(contentLayout, "Возраст ребенка", childAgeText(field(record, "child_birth_date")));
    addRow(contentLayout, "Вес ребенка", field(record, "child_weight"));
    addRow(contentLayout, "Рост ребенка", field(record, "child_height"));
    addRow(contentLayout, "Дата заполнения анкеты", field(record, "created_at"));

    addSection(contentLayout, "Причина обращения и анамнез");
    addRow(contentLayout,
           "Что послужило поводом для обращения? Какие особенности развития, поведения, формирования навыков вызывают беспокойство?",
           field(record, "reason"));
    addRow(contentLayout,
           "Семейный анамнез: речевые проблемы у родителей / близких родственников",
           field(record, "family_anamnesis"));
    addRow(contentLayout,
           "Особенности родов / беременности",
           birthFeatures);
    addRow(contentLayout,
           "От какой по счету беременности ребенок? На какой неделе родился?",
           field(record, "what_pregnansy"));
    addRow(contentLayout,
           "Заболевания во время беременности",
           field(record, "sick_while_pregnansy"));
    addRow(contentLayout,
           "Смещение шейных позвонков — какие методы применяли для исправления?",
           field(record, "displacement_of_the_cervical_vertebrae"));
    addRow(contentLayout,
           "Диагноз, выставленный после родов",
           field(record, "diagnosis_after_birth"));
    addRow(contentLayout,
           "Баллы по шкале Апгар",
           field(record, "agpar"));

    addSection(contentLayout, "Раннее развитие и здоровье");
    addRow(contentLayout, "Сон, аппетит", field(record, "quality_sleep_appetite"));
    addRow(contentLayout, "Болел ли ковидом", field(record, "covid"));
    addRow(contentLayout,
           "До какого возраста ребенок сосал соску / грудь / бутылку? Использует ли что-то сейчас?",
           field(record, "age_of_sosaniya"));
    addRow(contentLayout,
           "Соматические заболевания",
           field(record, "somatic_illnesses"));
    addRow(contentLayout,
           "Мозговые заболевания, травмы головы",
           field(record, "brain_injuries"));
    addRow(contentLayout,
           "Были ли частые поперхивания во время кормления и срыгивания?",
           field(record, "poperhivaniya"));
    addRow(contentLayout,
           "Ползал ли ребенок? Ползал ли как «раненый солдат»?",
           field(record, "crawling"));
    addRow(contentLayout,
           "Проводился ли специальный массаж? Для каких целей?",
           field(record, "spec_massage"));
    addRow(contentLayout, "В каком возрасте ребенок сел?", field(record, "age_of_sitting"));
    addRow(contentLayout, "В каком возрасте ребенок пошел?", field(record, "age_of_walking"));
    addRow(contentLayout,
           "Насколько ярко проявлялись «агу», «гу» и т. д.?",
           field(record, "brightness_of_syllables"));
    addRow(contentLayout,
           "В каком возрасте появился лепет («ба», «па», «ма»)?",
           field(record, "age_of_babbling"));
    addRow(contentLayout, "В каком возрасте появилась фраза?", field(record, "age_of_phrase"));
    addRow(contentLayout, "Делались ли прививки?", field(record, "vaccinations"));
    addRow(contentLayout,
           "Были ли недомогания или судороги, сопровождающиеся высокой температурой? В каком возрасте?",
           field(record, "malaise_and_cramps"));
    addRow(contentLayout,
           "Наличие у ребенка хронических заболеваний",
           somaticFeatures);

    addSection(contentLayout, "Речь, поведение и коммуникация");
    addRow(contentLayout,
           "Какие слова / звукоподражания / фразы есть на данный момент?",
           field(record, "words_syllables_for_now"));
    addRow(contentLayout, "Как ребенок выражает просьбы?", field(record, "asks"));
    addRow(contentLayout, "Ведущая рука", field(record, "main_hand"));
    addRow(contentLayout, "Как ребенок ведет себя в новых местах?", field(record, "new_places_behaviour"));
    addRow(contentLayout,
           "Как ребенок общается в семье или с хорошо знакомыми людьми?",
           field(record, "family_talking"));
    addRow(contentLayout,
           "Есть ли в поведении ребенка особенности, отличающие его от сверстников?",
           field(record, "peculiarities"));
    addRow(contentLayout,
           "Наблюдался ли ребенок у специалистов и по какому поводу?",
           field(record, "specialists"));
    addRow(contentLayout,
           "Отношение членов семьи к трудностям ребенка",
           familyAttitude);

    addSection(contentLayout, "Бытовые навыки и игры");
    addRow(contentLayout,
           "Доступны ли ребенку гаджеты? Сколько времени в день?",
           field(record, "technologies"));
    addRow(contentLayout,
           "Умеет ли ребенок кататься на самокате / велосипеде / беговеле?",
           field(record, "bicycle_riding"));
    addRow(contentLayout, "Любит ли кататься на горках?", field(record, "roller_coaster"));
    addRow(contentLayout, "Любимые игры ребенка или игрушки", field(record, "fav_games"));
    addRow(contentLayout,
           "С кем и как ребенок предпочитает играть: в одиночестве или в коллективе детей?",
           field(record, "play_alone_or_in_company"));
    addRow(contentLayout,
           "Умеет ли ребенок прыгать на двух ногах?",
           field(record, "jumping"));
    addRow(contentLayout,
           "Проблематично ли одеть или раздеть ребенка?",
           field(record, "problem_with_dressing"));
    addRow(contentLayout,
           "Сформированы ли навыки самообслуживания?",
           field(record, "self_service"));
    addRow(contentLayout,
           "Присутствует ли пищевая избирательность?",
           field(record, "food_chosing"));
    addRow(contentLayout, "Как спит ребенок?", field(record, "how_sleeps"));
    addRow(contentLayout,
           "Есть ли инстинкт самосохранения?",
           field(record, "instinct_of_self_preservation"));

    contentLayout->addStretch();
    scrollArea->setWidget(content);
    dialogLayout->addWidget(scrollArea);

    QDialogButtonBox* buttons = new QDialogButtonBox(QDialogButtonBox::Close, dialog);
    connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::reject);
    dialogLayout->addWidget(buttons);

    dialog->exec();
    dialog->deleteLater();
}
