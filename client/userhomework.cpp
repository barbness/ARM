#include "userhomework.h"
#include "ui_userhomework.h"
#include "homeworksessiondialog.h"

#include <QPushButton>

#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLayoutItem>
#include <QPixmap>
#include <QVBoxLayout>

UserHomework::UserHomework(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::UserHomework)
{
    ui->setupUi(this);

    showEmptyMessage("Пользователь не выбран");
}

UserHomework::~UserHomework()
{
    delete ui;
}

void UserHomework::setCurrentLogin(const QString &login)
{
    currentLogin = login.trimmed();
    loadHomework();
}

QString UserHomework::currentLoginValue() const
{
    return currentLogin;
}

void UserHomework::loadHomework()
{
    if (currentLogin.isEmpty()) {
        showEmptyMessage("Пользователь не выбран");
        return;
    }

    QString errorMessage;

    const QList<HomeworkImageData> homeworkItems =
        databasemanager::getUserHomeworkImages(currentLogin, errorMessage);

    if (!errorMessage.isEmpty()) {
        showEmptyMessage(errorMessage);
        return;
    }

    if (homeworkItems.isEmpty()) {
        showEmptyMessage("Для этого пользователя домашнее задание пока не назначено");
        return;
    }

    QMap<QString, QList<HomeworkImageData>> groupedHomework;

    for (const HomeworkImageData &item : homeworkItems) {
        QString typeName = item.homeworkType.trimmed();

        if (typeName.isEmpty()) {
            typeName = "Без типа";
        }

        groupedHomework[typeName].append(item);
    }

    clearHomeworkLayout();

    for (auto typeIt = groupedHomework.cbegin();
         typeIt != groupedHomework.cend();
         ++typeIt)
    {
        QWidget *typeWidget = createTypeWidget(typeIt.key(), typeIt.value());
        ui->homeworkListLayout->addWidget(typeWidget);
    }

    ui->homeworkListLayout->addStretch();
}

void UserHomework::clearHomeworkLayout()
{
    QLayoutItem *item = nullptr;

    while ((item = ui->homeworkListLayout->takeAt(0)) != nullptr) {
        if (QWidget *widget = item->widget()) {
            widget->deleteLater();
        }

        delete item;
    }
}

void UserHomework::showEmptyMessage(const QString &text)
{
    clearHomeworkLayout();

    QLabel *emptyLabel = new QLabel(text, ui->homeworkListContainer);
    emptyLabel->setObjectName("emptyHomeworkLabel");
    emptyLabel->setAlignment(Qt::AlignCenter);
    emptyLabel->setWordWrap(true);

    ui->homeworkListLayout->addWidget(emptyLabel);
    ui->homeworkListLayout->addStretch();
}

QWidget *UserHomework::createTypeWidget(
    const QString &typeName,
    const QList<HomeworkImageData> &items
    ) {
    QFrame *typeFrame = new QFrame(ui->homeworkListContainer);
    typeFrame->setObjectName("typeCard");

    QVBoxLayout *typeLayout = new QVBoxLayout(typeFrame);
    typeLayout->setSpacing(10);
    typeLayout->setContentsMargins(14, 12, 14, 14);

    QLabel *typeLabel = new QLabel(typeName, typeFrame);
    typeLabel->setObjectName("typeTitleLabel");
    typeLabel->setWordWrap(true);

    QLabel *countLabel = new QLabel(
        QString("Заданий: %1").arg(items.size()),
        typeFrame
        );
    countLabel->setWordWrap(true);

    QPushButton *startButton = new QPushButton("Начать выполнение", typeFrame);
    startButton->setCursor(Qt::PointingHandCursor);

    connect(startButton, &QPushButton::clicked, this, [this, typeName]() {
        openHomeworkSession(typeName);
    });

    typeLayout->addWidget(typeLabel);
    typeLayout->addWidget(countLabel);
    typeLayout->addWidget(startButton);

    return typeFrame;
}

void UserHomework::openHomeworkSession(const QString &typeName)
{
    HomeworkSessionDialog dialog(currentLogin, typeName, this);
    dialog.exec();

    loadHomework();
}