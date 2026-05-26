#ifndef HOMEWORK_H
#define HOMEWORK_H

#include <QWidget>
#include <QString>
#include <QMap>
#include <QList>
#include "databasemanager.h"

QT_BEGIN_NAMESPACE
namespace Ui {
class Homework;
}
QT_END_NAMESPACE

class QFrame;
class QVBoxLayout;

class Homework : public QWidget
{
    Q_OBJECT

public:
    explicit Homework(QWidget *parent = nullptr);
    ~Homework();

private slots:
    void onAddTypeClicked();

private:
    Ui::Homework *ui;

    QVBoxLayout *homeworkListLayout = nullptr;

    int typeCounter = 0;
    int subtypeCounter = 0;

    void setupHomeworkLayout();
    void loadHomeworkStorage();
    void clearHomeworkLayout();

    QFrame *createTypeWidget(
        const QString &title,
        const QMap<QString, QList<HomeworkImageData>> &subtypes
        );

    QFrame *createEmptyTypeWidget(const QString &title);

    QFrame *createSubtypeWidget(
        const QString &typeTitle,
        const QString &subtypeTitle,
        const QList<HomeworkImageData> &items
        );

    QFrame *createTaskImageWidget(const HomeworkImageData &item);

    void openAddSubtypeDialog(
        const QString &typeTitle,
        QVBoxLayout *subtypesLayout
        );

    void openAddTaskDialog(
        const QString &typeTitle,
        const QString &subtypeTitle
        );

    void openAttachTypeToUserDialog(const QString &typeTitle);

    void scrollToBottom();
};

#endif // HOMEWORK_H