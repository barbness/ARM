#ifndef PROFILESCREEN_H
#define PROFILESCREEN_H

#include <QString>
#include <QWidget>

namespace Ui {
class ProfileScreen;
}

class ProfileScreen : public QWidget
{
    Q_OBJECT

public:
    explicit ProfileScreen(QWidget *parent = nullptr);
    ~ProfileScreen();

    // Вызывайте после успешного входа пользователя в аккаунт.
    void setCurrentLogin(const QString& login);

private slots:
    // Автоматически подключается к кнопке btnViewQuestionnaire из .ui файла.
    void on_btnViewQuestionnaire_clicked();

private:
    Ui::ProfileScreen *ui;
    QString currentLogin;

    void loadProfileFromDatabase();
};

#endif // PROFILESCREEN_H
