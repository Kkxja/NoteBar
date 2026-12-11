#pragma once

#include <QObject>
#include <QVariantList>

#include "services/AuthService.h"

namespace notebar {

class AuthController : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool authenticated READ authenticated NOTIFY authenticatedChanged)
    Q_PROPERTY(bool initialPasswordSetupRequired READ initialPasswordSetupRequired NOTIFY profilesChanged)
    Q_PROPERTY(QVariantList profiles READ profiles NOTIFY profilesChanged)

public:
    explicit AuthController(AuthService& service, QObject* parent = nullptr);

    bool authenticated() const noexcept { return authenticated_; }
    bool initialPasswordSetupRequired() const;
    Q_INVOKABLE bool passwordSetupRequiredFor(const QString& username) const;
    QVariantList profiles() const;

    Q_INVOKABLE bool login(const QString& username, const QString& password);
    Q_INVOKABLE bool createProfile(const QString& username, const QString& password);
    Q_INVOKABLE bool setInitialPassword(const QString& username, const QString& password);
    Q_INVOKABLE void logout();

signals:
    void authenticatedChanged();
    void profilesChanged();
    void sessionStarted(qlonglong profileId);
    void sessionEnded();
    void loginFailed(const QString& message);

private:
    void startSession(std::int64_t profileId);

    AuthService& service_;
    bool authenticated_ = false;
};

} // namespace notebar
