#ifndef PROFILEFORMDIALOG_H
#define PROFILEFORMDIALOG_H

#include <QDialog>

class QTextBrowser;

class ProfileFormDialog : public QDialog
{
    Q_OBJECT

public:
    explicit ProfileFormDialog(int formId, QWidget* parent = nullptr);

private:
    QTextBrowser* textBrowser = nullptr;
};

#endif // PROFILEFORMDIALOG_H
