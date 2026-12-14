#pragma once

#include <QObject>
#include <QVariantList>

#include "services/AuthService.h"

namespace notebar {

class AuthController : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool authenticated READ authenticated NOTIFY authenticatedChanged)
    Q_PROPERTY(bool rememberSession READ rememberSession WRITE setRememberSession NOTIFY rememberSessionChanged)
    Q_PROPERTY(bool initialPasswordSetupRequired READ initialPasswordSetupRequired NOTIFY profilesChanged)
    Q_PROPERTY(QVariantList profiles READ profiles NOTIFY profilesChanged)
    Q_PROPERTY(QString currentUsername READ currentUsername NOTIFY authenticatedChanged)

public:
    explicit AuthController(AuthService& service, QObject* parent = nullptr);

    bool authenticated() const noexcept { return authenticated_; }
    bool rememberSession() const noexcept { return rememberSession_; }
    qlonglong currentProfileId() const noexcept { return currentProfileId_; }
    QString currentUsername() const;
    void setRememberSession(bool remember);
    bool initialPasswordSetupRequired() const;
    Q_INVOKABLE bool passwordSetupRequiredFor(const QString& username) const;
    QVariantList profiles() const;

    Q_INVOKABLE bool login(const QString& username, const QString& password);
    Q_INVOKABLE bool resumeSession(qlonglong profileId);
    Q_INVOKABLE bool createProfile(const QString& username, const QString& password);
    Q_INVOKABLE bool setInitialPassword(const QString& username, const QString& password);
    Q_INVOKABLE void logout();
    Q_INVOKABLE bool deleteAccount(const QString& password);

signals:
    void authenticatedChanged();
    void rememberSessionChanged();
    void profilesChanged();
    void sessionStarted(qlonglong profileId);
    void sessionEnded();
    void loginFailed(const QString& message);
    void accountDeletionStarted();
    void accountDeletionFinished(bool success);
    void accountDeletionFailed(const QString& message);

private:
    void startSession(std::int64_t profileId);

    AuthService& service_;
    bool authenticated_ = false;
    bool rememberSession_ = false;
    qlonglong currentProfileId_ = 0;
};

} // namespace notebar
