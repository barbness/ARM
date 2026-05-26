#ifndef AUTH_H
#define AUTH_H

#include <QWidget>
#include <QString>

class QStackedWidget;
class QLineEdit;
class QPushButton;
//class IAuthService;

class Auth : public QWidget
{
    Q_OBJECT

public:
    explicit Auth(QWidget *parent = nullptr);
    ~Auth() override = default;

signals:
    void loginSuccess(const QString& username);
    void registrationSuccess(const QString& username);

private slots:
    void handleLogin();
    void handleRegister();

    void showLoginPage();
    void showRegisterPage();
private:
    void setupUi();

private:
    // авторизация, написана с учетом существования сервера!
    //IAuthService* authService;

    QPushButton *showLoginButton;
    QPushButton *showRegisterButton;

    QStackedWidget *auth_stack;

    // вход
    QWidget *loginPage;
    QLineEdit *loginUsernameEdit;
    QLineEdit *loginPasswordEdit;
    QPushButton *loginButton;

    // регистрация
    QWidget *registerPage;
    QLineEdit *registerUsernameEdit;
    QLineEdit *registerPasswordEdit;
    QLineEdit *registerConfirmPasswordEdit;
    QPushButton *registerButton;
};

#endif // AUTH_H