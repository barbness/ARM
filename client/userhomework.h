#ifndef USERHOMEWORK_H
#define USERHOMEWORK_H

#include <QWidget>
#include <QString>
#include <QList>
#include <QMap>

#include "databasemanager.h"

namespace Ui {
class UserHomework;
}

class UserHomework : public QWidget
{
    Q_OBJECT

public:
    explicit UserHomework(QWidget *parent = nullptr);
    ~UserHomework() override;

    void setCurrentLogin(const QString &login);
    QString currentLoginValue() const;

public slots:
    void loadHomework();

private:
    Ui::UserHomework *ui;
    QString currentLogin;

    void clearHomeworkLayout();
    void showEmptyMessage(const QString &text);

    QWidget *createTypeWidget(const QString &typeName, const QList<HomeworkImageData> &items);
    void openHomeworkSession(const QString &typeName);
};

#endif // USERHOMEWORK_H