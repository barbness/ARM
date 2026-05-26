#ifndef USERFORM_H
#define USERFORM_H

#include <QWidget>
#include <QButtonGroup>
#include <QAbstractButton>
#include <initializer_list>
#include <QString>

namespace Ui {
class userForm;
}

class userForm : public QWidget
{
    Q_OBJECT

public:
    explicit userForm(QWidget *parent = nullptr);
    ~userForm();

    void setCurrentLogin(const QString& login);

signals:
    void formCompleted();

private slots:
    void on_doneButton_clicked();

private:
    Ui::userForm *ui;

    QString currentLogin;

    void setupExclusiveGroups();
    void addExclusiveGroup(std::initializer_list<QAbstractButton*> buttons);

    QString checkedText(std::initializer_list<QAbstractButton*> buttons) const;
    QStringList checkedTexts(std::initializer_list<QAbstractButton*> buttons) const;
};

#endif // USERFORM_H