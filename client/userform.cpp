#include "userform.h"
#include "ui_userform.h"
#include "databasemanager.h"
#include "Network.h"

#include <QMessageBox>
#include <QStringList>

userForm::userForm(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::userForm)
{
    ui->setupUi(this);
    setupExclusiveGroups();
}

userForm::~userForm()
{
    delete ui;
}

void userForm::addExclusiveGroup(std::initializer_list<QAbstractButton*> buttons)
{
    QButtonGroup *group = new QButtonGroup(this);
    group->setExclusive(true);

    for (QAbstractButton *button : buttons) {
        group->addButton(button);
    }
}

void userForm::setupExclusiveGroups()
{
    // Проблематично ли одеть или раздеть ребенка?
    addExclusiveGroup({ ui->checkBox_303, ui->checkBox_304, ui->checkBox_305 });

    // Сформированы ли навыки самообслуживания?
    addExclusiveGroup({ ui->checkBox_282, ui->checkBox_283, ui->checkBox_284 });

    // Болел ли ковидом?
    addExclusiveGroup({ ui->checkBox_280, ui->checkBox_281 });

    // Делались ли прививки?
    addExclusiveGroup({ ui->checkBox_278, ui->checkBox_279 });

    // Умеет ли кататься на велосипеде итд?
    addExclusiveGroup({ ui->checkBox_296, ui->checkBox_297 });

    // Любит ли кататься на горках
    addExclusiveGroup({ ui->checkBox_298, ui->checkBox_299, ui->checkBox_300 });

    // Умеет ли прыгать на двух ногах
    addExclusiveGroup({ ui->checkBox_301, ui->checkBox_302 });

    // Избирательность в еде
    addExclusiveGroup({ ui->checkBox_285, ui->checkBox_286, ui->checkBox_287 });

    // Инстинкт самосохранения
    addExclusiveGroup({ ui->checkBox_288, ui->checkBox_289, ui->checkBox_290 });
}

void userForm::setCurrentLogin(const QString& login)
{
    currentLogin = login;
}

QString userForm::checkedText(std::initializer_list<QAbstractButton*> buttons) const
{
    for (QAbstractButton *button : buttons) {
        if (button && button->isChecked()) {
            return button->text();
        }
    }

    return QString();
}

QStringList userForm::checkedTexts(std::initializer_list<QAbstractButton*> buttons) const
{
    QStringList result;

    for (QAbstractButton *button : buttons) {
        if (button && button->isChecked()) {
            result << button->text();
        }
    }

    return result;
}

void userForm::on_doneButton_clicked()
{
    if (currentLogin.isEmpty()) {
        QMessageBox::critical(this, "Ошибка", "Не найден текущий пользователь.");
        return;
    }

    UserFormData formData;

    formData.childFullName = ui->FIOLineEdit_5->text().trimmed();
    formData.childBirthDate = ui->birthDateLineEdit_5->text().trimmed();
    formData.childWeight = ui->weightLineEdit_8->text().trimmed();
    formData.childHeight = ui->heightLineEdit_5->text().trimmed();
    formData.parentFullName = ui->FIOParentLineEdit_5->text().trimmed();
    formData.reason = ui->whyAskedTextEdit_5->toPlainText().trimmed();
    formData.familyAnamnesis = ui->familyAnamnezTextEdit_5->toPlainText().trimmed();
    formData.whatPregnancy = ui->lineEdit_50->text().trimmed();
    formData.sickWhilePregnancy = ui->lineEdit_51->text().trimmed();
    formData.displacementOfTheCervicalVertebrae = ui->textEdit_23->toPlainText().trimmed();
    formData.diagnosisAfterBirth = ui->textEdit_24->toPlainText().trimmed();
    formData.agpar = ui->spinBox_10->value();
    formData.qualitySleepAppetite = ui->sleep->text().trimmed();
    formData.ageOfSosaniya = ui->lineEdit_139->text().trimmed();
    formData.somaticIllnesses = ui->textEdit_48->toPlainText().trimmed();
    formData.brainInjuries = ui->textEdit_49->toPlainText().trimmed();
    formData.poperhivaniya = ui->lineEdit_140->text().trimmed();
    formData.crawling = ui->lineEdit_141->text().trimmed();
    formData.specMassage = ui->lineEdit_134->text().trimmed();
    formData.ageOfSitting = ui->lineEdit_136->text().trimmed();
    formData.ageOfWalking = ui->lineEdit_137->text().trimmed();
    formData.brightnessOfSyllables = ui->lineEdit_132->text().trimmed();
    formData.ageOfBabbling = ui->lineEdit_138->text().trimmed();
    formData.ageOfPhrase = ui->lineEdit_144->text().trimmed();
    formData.malaiseAndCramps = ui->lineEdit_135->text().trimmed();
    formData.wordsSyllablesForNow = ui->lineEdit_127->text().trimmed();
    formData.asks = ui->lineEdit_128->text().trimmed();
    formData.mainHand = ui->lineEdit_129->text().trimmed();
    formData.newPlacesBehaviour = ui->lineEdit_130->text().trimmed();
    formData.familyTalking = ui->lineEdit_131->text().trimmed();
    formData.peculiarities = ui->textEdit_47->toPlainText().trimmed();
    formData.specialists = ui->textEdit_51->toPlainText().trimmed();
    formData.technologies = ui->lineEdit_142->text().trimmed();
    formData.favGames = ui->lineEdit_142->text().trimmed();
    formData.playAloneOrInCompany = ui->lineEdit_144->text().trimmed();
    formData.howSleeps = ui->textEdit_50->toPlainText().trimmed();


    formData.covid = checkedText({
        ui->checkBox_280,
        ui->checkBox_281
    });

    formData.vaccinations = checkedText({
        ui->checkBox_278,
        ui->checkBox_279
    });

    formData.bicycleRiding = checkedText({
        ui->checkBox_296,
        ui->checkBox_297
    });

    formData.rollerCoaster = checkedText({
        ui->checkBox_298,
        ui->checkBox_299,
        ui->checkBox_300
    });

    formData.jumping = checkedText({
        ui->checkBox_301,
        ui->checkBox_302,
    });

    formData.problemWithDressing = checkedText({
        ui->checkBox_303,
        ui->checkBox_304,
        ui->checkBox_305
    });

    formData.selfService = checkedText({
        ui->checkBox_282,
        ui->checkBox_283,
        ui->checkBox_284
    });

    formData.foodChoosing = checkedText({
        ui->checkBox_285,
        ui->checkBox_286,
        ui->checkBox_287
    });

    formData.instinctOfSelfPreservation = checkedText({
        ui->checkBox_288,
        ui->checkBox_289,
        ui->checkBox_290
    });

    formData.birthFeatures = checkedTexts({
        ui->checkBox_111,
        ui->checkBox_112,
        ui->checkBox_157,
        ui->checkBox_158,
        ui->checkBox_159,
        ui->checkBox_160,
        ui->checkBox_161,
        ui->checkBox_162,
        ui->checkBox_163,
    });

    formData.somaticFeatures = checkedTexts({
        ui->checkBox_271,
        ui->checkBox_272,
        ui->checkBox_273,
        ui->checkBox_274,
        ui->checkBox_275,
        ui->checkBox_276,
        ui->checkBox_277,
    });

    formData.attitudeOfFamilyMembers = checkedTexts({
        ui->checkBox_291,
        ui->checkBox_292,
        ui->checkBox_293,
        ui->checkBox_294,
        ui->checkBox_295,
    });

    if (formData.childFullName.isEmpty()
        || formData.childBirthDate.isEmpty()
        || formData.parentFullName.isEmpty()
        || formData.reason.isEmpty()) {
        QMessageBox::warning(
            this,
            "Ошибка",
            "Заполните обязательные поля: ФИО ребенка, дату рождения, ФИО родителя и причину обращения."
            );
        return;
    }

    QString errorMessage;
    QString passwordHash;

    if (!databasemanager::getUserPasswordHash(currentLogin, passwordHash, errorMessage)) {
        QMessageBox::critical(this, "Ошибка", errorMessage);
        return;
    }

    // Сначала отправляем регистрацию на сервер.
    // Это единственное место, где логин, пароль и анкета уходят на сервер,
    // поэтому данные не отправляются раньше заполнения анкеты.
    if (!sendCompletedRegistrationToServer(currentLogin, passwordHash, formData, errorMessage)) {
        QMessageBox::critical(
            this,
            "Ошибка отправки на сервер",
            errorMessage
            );
        return;
    }

    // После успешной отправки на сервер сохраняем копию анкеты локально,
    // чтобы профиль можно было открыть на этом компьютере без повторной загрузки.
    if (!databasemanager::saveUserForm(currentLogin, formData, errorMessage)) {
        QMessageBox::critical(this, "Ошибка сохранения анкеты", errorMessage);
        return;
    }

    QMessageBox::information(
        this,
        "Успех",
        "Регистрация завершена. Логин, пароль и анкета отправлены на сервер."
        );

    emit formCompleted();
}