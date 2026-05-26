#include "auth.h"
#include "databasemanager.h"

#include <QTabWidget>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>
#include <QFormLayout>
#include <QMessageBox>
#include <QStackedWidget>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QCryptographicHash>
#include <QRandomGenerator>
#include <QDebug>
#include <QRegularExpression>

Auth::Auth(QWidget *parent) //потом в первое поле добавляем IAuthService* authService
    : QWidget(parent),
    //authService(authService)
    showLoginButton(nullptr),
    showRegisterButton(nullptr),
    auth_stack(nullptr),
    loginPage(nullptr),
    loginUsernameEdit(nullptr),
    loginPasswordEdit(nullptr),
    loginButton(nullptr),
    registerPage(nullptr),
    registerUsernameEdit(nullptr),
    registerPasswordEdit(nullptr),
    registerConfirmPasswordEdit(nullptr),
    registerButton(nullptr)
{
    setupUi();
}

void Auth::setupUi()
{
    setWindowTitle("Авторизация");
    resize(705, 250);

    showLoginButton = new QPushButton("Вход", this);
    showRegisterButton = new QPushButton("Регистрация", this);

    QHBoxLayout *switchLayout = new QHBoxLayout;
    switchLayout->addWidget(showLoginButton);
    switchLayout->addWidget(showRegisterButton);

    auth_stack = new QStackedWidget(this);

    // вход
    loginPage = new QWidget(this);

    loginUsernameEdit = new QLineEdit(loginPage);
    loginPasswordEdit = new QLineEdit(loginPage);
    loginPasswordEdit->setEchoMode(QLineEdit::Password);

    loginButton = new QPushButton("Войти", loginPage);

    QFormLayout *loginFormLayout = new QFormLayout;
    loginFormLayout->addRow("Логин:", loginUsernameEdit);
    loginFormLayout->addRow("Пароль:", loginPasswordEdit);

    QVBoxLayout *loginLayout = new QVBoxLayout(loginPage);
    loginLayout->addLayout(loginFormLayout);
    loginLayout->addWidget(loginButton);

    // регистрация
    registerPage = new QWidget(this);

    registerUsernameEdit = new QLineEdit(registerPage);
    registerPasswordEdit = new QLineEdit(registerPage);
    registerConfirmPasswordEdit = new QLineEdit(registerPage);

    registerPasswordEdit->setEchoMode(QLineEdit::Password);
    registerConfirmPasswordEdit->setEchoMode(QLineEdit::Password);

    registerButton = new QPushButton("Зарегистрироваться", registerPage);

    QFormLayout *registerFormLayout = new QFormLayout;
    registerFormLayout->addRow("Логин:", registerUsernameEdit);
    registerFormLayout->addRow("Пароль:", registerPasswordEdit);
    registerFormLayout->addRow("Подтвердите пароль:", registerConfirmPasswordEdit);

    QVBoxLayout *registerLayout = new QVBoxLayout(registerPage);
    registerLayout->addLayout(registerFormLayout);
    registerLayout->addWidget(registerButton);

    // добавляем вкладки
    auth_stack->addWidget(loginPage);
    auth_stack->addWidget(registerPage);

    auth_stack->setCurrentWidget(loginPage); // по умолчанию вход

    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->addLayout(switchLayout);
    mainLayout->addWidget(auth_stack);
    setLayout(mainLayout);

    // сигналы
    connect(showLoginButton, &QPushButton::clicked, this, &Auth::showLoginPage);
    connect(showRegisterButton, &QPushButton::clicked, this, &Auth::showRegisterPage);
    connect(loginButton, &QPushButton::clicked, this, &Auth::handleLogin);
    connect(registerButton, &QPushButton::clicked, this, &Auth::handleRegister);
}

void Auth::showLoginPage(){
    auth_stack->setCurrentWidget(loginPage);
}

void Auth::showRegisterPage(){
    auth_stack->setCurrentWidget(registerPage);
}

void Auth::handleLogin()
{
    QString username = loginUsernameEdit->text().trimmed();
    QString password = loginPasswordEdit->text().trimmed();

    if (username.isEmpty() || password.isEmpty()) {
        QMessageBox::warning(this, "Ошибка", "Введите логин и пароль.");
        return;
    }

    QString errorMessage;

    if(databasemanager::loginUser(username, password, errorMessage)){
        QMessageBox::information(this, "Успех!", "Вход выполнен успешно.");

        emit loginSuccess(username);
    } else {
        QMessageBox::critical(this, "Ошибка!", errorMessage);
    }
}

void Auth::handleRegister()
{
    QString username = registerUsernameEdit->text().trimmed();
    QString password = registerPasswordEdit->text();

    if (password.contains(QRegularExpression("\\s"))) {
        QMessageBox::warning(this, "Ошибка", "Пароль не должен содержать пробелы.");
        return;
    }

    QString confirmPassword = registerConfirmPasswordEdit->text().trimmed();

    if (username.isEmpty() || password.isEmpty() || confirmPassword.isEmpty()) {
        QMessageBox::warning(this, "Ошибка", "Заполните все поля.");
        return;
    }

    if (password != confirmPassword) {
        QMessageBox::warning(this, "Ошибка", "Пароли не совпадают.");
        return;
    }

    QString errorMessage;

    if (databasemanager::registerUser(username, password, errorMessage)) {
        registerUsernameEdit->clear();
        registerPasswordEdit->clear();
        registerConfirmPasswordEdit->clear();

        loginUsernameEdit->setText(username);
        loginPasswordEdit->clear();

        // ВАЖНО: сервер здесь не вызывается.
        // Данные уйдут на сервер только из userForm::on_doneButton_clicked(),
        // когда пользователь полностью заполнит анкету.
        emit registrationSuccess(username);
    } else {
        QMessageBox::critical(this, "Ошибка!", errorMessage);
    }
}