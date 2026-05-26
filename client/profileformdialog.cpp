#include "profileformdialog.h"

#include <QDialogButtonBox>
#include <QTextBrowser>
#include <QVBoxLayout>

#include "databasemanager.h"

ProfileFormDialog::ProfileFormDialog(int formId, QWidget* parent)
    : QDialog(parent)
    , textBrowser(new QTextBrowser(this))
{
    setWindowTitle("Анкета пользователя");
    resize(760, 620);

    textBrowser->setOpenExternalLinks(false);
    textBrowser->setStyleSheet(
        "QTextBrowser {"
        "  font-size: 13pt;"
        "  background: #ffffff;"
        "  border: 1px solid #d0d7de;"
        "  border-radius: 12px;"
        "  padding: 14px;"
        "}"
        );

    QString errorMessage;
    const QString formText = databasemanager::getUserFormTextById(formId, errorMessage);

    if (!errorMessage.isEmpty()) {
        textBrowser->setPlainText("Ошибка загрузки анкеты: " + errorMessage);
    }
    else {
        textBrowser->setPlainText(formText);
    }

    QDialogButtonBox* buttonBox = new QDialogButtonBox(QDialogButtonBox::Close, this);
    connect(buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);

    QVBoxLayout* layout = new QVBoxLayout(this);
    layout->setContentsMargins(18, 18, 18, 18);
    layout->setSpacing(12);
    layout->addWidget(textBrowser);
    layout->addWidget(buttonBox);
    setLayout(layout);
}
