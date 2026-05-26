#include "homework.h"
#include "ui_homework.h"

#include "databasemanager.h"

#include <QFrame>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QToolButton>
#include <QInputDialog>
#include <QFileDialog>
#include <QMessageBox>
#include <QScrollBar>
#include <QTimer>
#include <QPixmap>
#include <QFileInfo>
#include <QLineEdit>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QPushButton>
#include <QBuffer>

Homework::Homework(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::Homework)
{
    ui->setupUi(this);

    setupHomeworkLayout();

    connect(ui->toolButton, &QToolButton::clicked,
            this, &Homework::onAddTypeClicked);

    loadHomeworkStorage();
}

Homework::~Homework()
{
    delete ui;
}

void Homework::setupHomeworkLayout()
{
    ui->progressLabel->setText("Домашнее задание:");
    ui->label->setText("Добавить тип заданий:");

    homeworkListLayout = ui->homeworkListLayout;

    homeworkListLayout->setContentsMargins(20, 20, 20, 20);
    homeworkListLayout->setSpacing(14);
    homeworkListLayout->setAlignment(Qt::AlignTop);
}

void Homework::onAddTypeClicked()
{
    bool ok = false;

    QString title = QInputDialog::getText(
        this,
        "Новый тип заданий",
        "Введите название типа:",
        QLineEdit::Normal,
        QString("Новый тип %1").arg(typeCounter + 1),
        &ok
        );

    title = title.trimmed();

    if (!ok || title.isEmpty()) {
        return;
    }

    typeCounter++;

    QFrame *typeWidget = createEmptyTypeWidget(title);
    homeworkListLayout->insertWidget(
        qMax(0, homeworkListLayout->count() - 1),
        typeWidget
        );

    scrollToBottom();
}

QFrame *Homework::createTypeWidget(
    const QString &title,
    const QMap<QString, QList<HomeworkImageData>> &subtypes
    ) {
    QFrame *typeFrame = new QFrame(this);
    typeFrame->setObjectName("typeFrame");

    typeFrame->setStyleSheet(
        "QFrame#typeFrame {"
        "   background-color: white;"
        "   border: 1px solid #d9e2ef;"
        "   border-radius: 16px;"
        "}"
        );

    QVBoxLayout *typeLayout = new QVBoxLayout(typeFrame);
    typeLayout->setContentsMargins(16, 16, 16, 16);
    typeLayout->setSpacing(12);

    QHBoxLayout *headerLayout = new QHBoxLayout();

    QLabel *titleLabel = new QLabel(title, typeFrame);
    titleLabel->setStyleSheet(
        "font-size: 20px;"
        "font-weight: 700;"
        "color: #1f2937;"
        );

    QPushButton *attachButton = new QPushButton("Прикрепить", typeFrame);
    attachButton->setCursor(Qt::PointingHandCursor);
    attachButton->setStyleSheet(
        "QPushButton {"
        "   background-color: #eef4ff;"
        "   color: #0969da;"
        "   border: 1px solid #c8dcff;"
        "   border-radius: 8px;"
        "   padding: 6px 10px;"
        "}"
        "QPushButton:hover {"
        "   background-color: #dbeafe;"
        "}"
        );

    QToolButton *addSubtypeButton = new QToolButton(typeFrame);
    addSubtypeButton->setText("+");
    addSubtypeButton->setToolTip("Добавить подтип");
    addSubtypeButton->setFixedSize(34, 34);

    addSubtypeButton->setStyleSheet(
        "QToolButton {"
        "   background-color: #2D8CFF;"
        "   color: white;"
        "   border-radius: 17px;"
        "   font-size: 22px;"
        "   font-weight: bold;"
        "   border: none;"
        "}"
        "QToolButton:hover {"
        "   background-color: #1F6FD1;"
        "}"
        );

    headerLayout->addWidget(titleLabel);
    headerLayout->addStretch();
    headerLayout->addWidget(attachButton);
    headerLayout->addWidget(addSubtypeButton);

    QVBoxLayout *subtypesLayout = new QVBoxLayout();
    subtypesLayout->setSpacing(8);
    subtypesLayout->setContentsMargins(16, 4, 0, 0);

    typeLayout->addLayout(headerLayout);
    typeLayout->addLayout(subtypesLayout);

    for (auto subtypeIt = subtypes.cbegin(); subtypeIt != subtypes.cend(); ++subtypeIt) {
        subtypesLayout->addWidget(
            createSubtypeWidget(title, subtypeIt.key(), subtypeIt.value())
            );
    }

    connect(addSubtypeButton, &QToolButton::clicked, this, [this, title, subtypesLayout]() {
        openAddSubtypeDialog(title, subtypesLayout);
    });

    connect(attachButton, &QPushButton::clicked, this, [this, title]() {
        openAttachTypeToUserDialog(title);
    });

    return typeFrame;
}

QFrame *Homework::createTaskImageWidget(const HomeworkImageData &item)
{
    QFrame *taskFrame = new QFrame(this);
    taskFrame->setObjectName("taskFrame");

    taskFrame->setStyleSheet(
        "QFrame#taskFrame {"
        "   background-color: white;"
        "   border: 1px solid #e5e7eb;"
        "   border-radius: 8px;"
        "}"
        );

    QHBoxLayout *taskLayout = new QHBoxLayout(taskFrame);
    taskLayout->setContentsMargins(10, 8, 10, 8);
    taskLayout->setSpacing(10);

    QLabel *imageLabel = new QLabel(taskFrame);
    imageLabel->setFixedSize(90, 70);
    imageLabel->setAlignment(Qt::AlignCenter);

    QPixmap pixmap;
    pixmap.loadFromData(item.imageData);

    if (!pixmap.isNull()) {
        imageLabel->setPixmap(
            pixmap.scaled(
                imageLabel->size(),
                Qt::KeepAspectRatio,
                Qt::SmoothTransformation
                )
            );
    } else {
        imageLabel->setText("Нет превью");
    }

    QLabel *textLabel = new QLabel(taskFrame);
    textLabel->setWordWrap(true);

    textLabel->setText(
        QString("%1\nСказать: %2\nЗвук: %3")
            .arg(item.fileName)
            .arg(item.referenceText.trimmed().isEmpty() ? "—" : item.referenceText)
            .arg(item.targetSound.trimmed().isEmpty() ? "—" : item.targetSound)
        );

    textLabel->setStyleSheet(
        "font-size: 14px;"
        "color: #374151;"
        );

    taskLayout->addWidget(imageLabel);
    taskLayout->addWidget(textLabel);
    taskLayout->addStretch();

    return taskFrame;
}

void Homework::clearHomeworkLayout()
{
    if (!homeworkListLayout) {
        return;
    }

    while (QLayoutItem *item = homeworkListLayout->takeAt(0)) {
        if (QWidget *widget = item->widget()) {
            widget->deleteLater();
        }

        if (QLayout *layout = item->layout()) {
            while (QLayoutItem *child = layout->takeAt(0)) {
                if (QWidget *childWidget = child->widget()) {
                    childWidget->deleteLater();
                }
                delete child;
            }
            delete layout;
        }

        delete item;
    }
}

void Homework::scrollToBottom()
{
    QTimer::singleShot(0, this, [=]() {
        ui->scrollArea->verticalScrollBar()->setValue(
            ui->scrollArea->verticalScrollBar()->maximum()
            );
    });
}

void Homework::loadHomeworkStorage()
{
    clearHomeworkLayout();

    QString errorMessage;
    QList<HomeworkImageData> items =
        databasemanager::getAllHomeworkImages(errorMessage);

    if (!errorMessage.isEmpty()) {
        QMessageBox::warning(this, "Ошибка", errorMessage);
        return;
    }

    if (items.isEmpty()) {
        QLabel *emptyLabel = new QLabel("Хранилище заданий пока пустое", this);
        emptyLabel->setStyleSheet("color: #6b7280; font-size: 15px;");
        homeworkListLayout->addWidget(emptyLabel);
        return;
    }

    QMap<QString, QMap<QString, QList<HomeworkImageData>>> grouped;

    for (const HomeworkImageData &item : items) {
        QString type = item.homeworkType.trimmed();
        QString subtype = item.homeworkSubtype.trimmed();

        if (type.isEmpty()) {
            type = "Без типа";
        }

        if (subtype.isEmpty()) {
            subtype = "Без подтипа";
        }

        grouped[type][subtype].append(item);
    }

    for (auto typeIt = grouped.cbegin(); typeIt != grouped.cend(); ++typeIt) {
        homeworkListLayout->addWidget(
            createTypeWidget(typeIt.key(), typeIt.value())
            );
    }

    homeworkListLayout->addStretch();
}

QFrame *Homework::createEmptyTypeWidget(const QString &title)
{
    QMap<QString, QList<HomeworkImageData>> emptySubtypes;
    return createTypeWidget(title, emptySubtypes);
}

void Homework::openAddSubtypeDialog(
    const QString &typeTitle,
    QVBoxLayout *subtypesLayout
    ) {
    bool ok = false;

    QString subtypeTitle = QInputDialog::getText(
        this,
        "Новый подтип",
        "Введите название подтипа:",
        QLineEdit::Normal,
        QString("Новый подтип %1").arg(subtypeCounter + 1),
        &ok
        );

    subtypeTitle = subtypeTitle.trimmed();

    if (!ok || subtypeTitle.isEmpty()) {
        return;
    }

    subtypeCounter++;

    QFrame *subtypeWidget =
        createSubtypeWidget(typeTitle, subtypeTitle, QList<HomeworkImageData>());

    subtypesLayout->addWidget(subtypeWidget);

    scrollToBottom();
}

QFrame *Homework::createSubtypeWidget(
    const QString &typeTitle,
    const QString &subtypeTitle,
    const QList<HomeworkImageData> &items
    ) {
    QFrame *subtypeFrame = new QFrame(this);
    subtypeFrame->setObjectName("subtypeFrame");

    subtypeFrame->setStyleSheet(
        "QFrame#subtypeFrame {"
        "   background-color: #f7f9fc;"
        "   border: 1px solid #e1e7ef;"
        "   border-radius: 12px;"
        "}"
        );

    QVBoxLayout *subtypeLayout = new QVBoxLayout(subtypeFrame);
    subtypeLayout->setContentsMargins(14, 12, 14, 12);
    subtypeLayout->setSpacing(8);

    QHBoxLayout *headerLayout = new QHBoxLayout();

    QLabel *titleLabel = new QLabel(subtypeTitle, subtypeFrame);
    titleLabel->setStyleSheet(
        "font-size: 16px;"
        "font-weight: 600;"
        "color: #374151;"
        );

    QToolButton *addTaskButton = new QToolButton(subtypeFrame);
    addTaskButton->setText("+");
    addTaskButton->setToolTip("Добавить картинку задания");
    addTaskButton->setFixedSize(26, 26);

    addTaskButton->setStyleSheet(
        "QToolButton {"
        "   background-color: #eef4ff;"
        "   color: #2D8CFF;"
        "   border-radius: 13px;"
        "   font-size: 18px;"
        "   font-weight: bold;"
        "   border: 1px solid #c8dcff;"
        "}"
        "QToolButton:hover {"
        "   background-color: #dbeafe;"
        "}"
        );

    headerLayout->addWidget(titleLabel);
    headerLayout->addStretch();
    headerLayout->addWidget(addTaskButton);

    QVBoxLayout *tasksLayout = new QVBoxLayout();
    tasksLayout->setSpacing(6);
    tasksLayout->setContentsMargins(14, 4, 0, 0);

    subtypeLayout->addLayout(headerLayout);
    subtypeLayout->addLayout(tasksLayout);

    for (const HomeworkImageData &item : items) {
        tasksLayout->addWidget(createTaskImageWidget(item));
    }

    connect(addTaskButton, &QToolButton::clicked, this, [this, typeTitle, subtypeTitle]() {
        openAddTaskDialog(typeTitle, subtypeTitle);
    });

    return subtypeFrame;
}

void Homework::openAddTaskDialog(
    const QString &typeTitle,
    const QString &subtypeTitle
    ) {
    QDialog dialog(this);
    dialog.setWindowTitle("Новое задание");
    dialog.resize(460, 260);

    QVBoxLayout *mainLayout = new QVBoxLayout(&dialog);
    QFormLayout *formLayout = new QFormLayout();

    QLineEdit *imagePathEdit = new QLineEdit(&dialog);
    imagePathEdit->setReadOnly(true);

    QPushButton *selectImageButton =
        new QPushButton("Выбрать картинку", &dialog);

    QHBoxLayout *imageLayout = new QHBoxLayout();
    imageLayout->addWidget(imagePathEdit);
    imageLayout->addWidget(selectImageButton);

    QLineEdit *referenceTextEdit = new QLineEdit(&dialog);
    referenceTextEdit->setPlaceholderText("Например: рыба");

    QLineEdit *targetSoundEdit = new QLineEdit(&dialog);
    targetSoundEdit->setPlaceholderText("Например: р");

    QLineEdit *instructionEdit = new QLineEdit(&dialog);
    instructionEdit->setPlaceholderText("Например: Скажи слово");

    formLayout->addRow("Картинка:", imageLayout);
    formLayout->addRow("Что должен сказать ребёнок:", referenceTextEdit);
    formLayout->addRow("Целевой звук:", targetSoundEdit);
    formLayout->addRow("Инструкция:", instructionEdit);

    mainLayout->addLayout(formLayout);

    QDialogButtonBox *buttons =
        new QDialogButtonBox(
            QDialogButtonBox::Ok | QDialogButtonBox::Cancel,
            &dialog
            );

    mainLayout->addWidget(buttons);

    connect(selectImageButton, &QPushButton::clicked, &dialog, [&]() {
        QString imagePath = QFileDialog::getOpenFileName(
            &dialog,
            "Выберите картинку задания",
            "",
            "Изображения (*.png *.jpg *.jpeg *.bmp *.gif *.webp);;Все файлы (*.*)"
            );

        if (!imagePath.isEmpty()) {
            imagePathEdit->setText(imagePath);
        }
    });

    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&]() {
        if (imagePathEdit->text().trimmed().isEmpty()) {
            QMessageBox::warning(&dialog, "Ошибка", "Выберите картинку.");
            return;
        }

        if (referenceTextEdit->text().trimmed().isEmpty()) {
            QMessageBox::warning(
                &dialog,
                "Ошибка",
                "Введите текст, который ребёнок должен сказать."
                );
            return;
        }

        QString errorMessage;

        if (!databasemanager::addImage(
                imagePathEdit->text(),
                typeTitle,
                subtypeTitle,
                referenceTextEdit->text(),
                targetSoundEdit->text(),
                instructionEdit->text(),
                errorMessage
                )) {
            QMessageBox::warning(&dialog, "Ошибка", errorMessage);
            return;
        }

        dialog.accept();
    });

    connect(buttons, &QDialogButtonBox::rejected,
            &dialog, &QDialog::reject);

    if (dialog.exec() == QDialog::Accepted) {
        loadHomeworkStorage();
        scrollToBottom();
    }
}

void Homework::openAttachTypeToUserDialog(const QString &typeTitle)
{
    QString errorMessage;
    QList<ProfileListItem> profiles =
        databasemanager::getProfilesList(errorMessage);

    if (!errorMessage.isEmpty()) {
        QMessageBox::warning(this, "Ошибка", errorMessage);
        return;
    }

    if (profiles.isEmpty()) {
        QMessageBox::information(this, "Пользователи", "Пока нет пользователей с анкетами.");
        return;
    }

    QDialog dialog(this);
    dialog.setWindowTitle("Прикрепить тип задания");
    dialog.resize(380, 460);

    QVBoxLayout *layout = new QVBoxLayout(&dialog);

    QLabel *titleLabel = new QLabel(
        "Выберите пользователя для типа:\n" + typeTitle,
        &dialog
        );
    titleLabel->setWordWrap(true);
    titleLabel->setStyleSheet("font-weight: 600; font-size: 15px;");

    layout->addWidget(titleLabel);

    for (const ProfileListItem &profile : profiles) {
        QPushButton *button =
            new QPushButton(profile.childFullName.trimmed().isEmpty()
                                ? profile.login
                                : profile.childFullName,
                            &dialog);

        button->setCursor(Qt::PointingHandCursor);

        connect(button, &QPushButton::clicked, &dialog, [&, profile]() {
            QString attachError;

            if (!databasemanager::attachHomeworkTypeToUser(
                    profile.login,
                    typeTitle,
                    attachError
                    )) {
                QMessageBox::warning(&dialog, "Ошибка", attachError);
                return;
            }

            QMessageBox::information(
                &dialog,
                "Готово",
                "Тип задания прикреплён пользователю."
                );

            dialog.accept();
        });

        layout->addWidget(button);
    }

    dialog.exec();
}