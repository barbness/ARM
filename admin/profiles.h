#ifndef PROFILES_H
#define PROFILES_H

#include <QWidget>
#include <QString>
#include <QStringList>
#include "databasemanager.h"

namespace Ui {
class Profiles;
}

class QLayout;

class Profiles : public QWidget
{
    Q_OBJECT

public:
    explicit Profiles(QWidget* parent = nullptr);
    ~Profiles();

public slots:
    void loadProfiles();

private slots:
    void showProfileForm(const ProfileListItem& profile);

private:
    Ui::Profiles* ui;

    void clearLayout(QLayout* layout);
    QString dashIfEmpty(const QString& value) const;
    QString listToText(const QStringList& values) const;
    QString childAgeText(const QString& birthDateText) const;

    QWidget* createProfileCard(const ProfileListItem& profile);
    QWidget* createAttachedTypesBlock(const ProfileListItem& profile);
    QWidget* createShortProgressBlock(const ProfileListItem& profile);

    void openFullProgressDialog(const ProfileListItem& profile);
};

#endif // PROFILES_H
