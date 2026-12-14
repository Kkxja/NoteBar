#include "controllers/AuthController.h"
#include <exception>
#include <QDebug>

namespace notebar {

AuthController::AuthController(AuthService& service, QObject* parent)
    : QObject(parent), service_(service) {}

void AuthController::setRememberSession(bool remember) {
    if (rememberSession_ == remember) return;
    rememberSession_ = remember;
    emit rememberSessionChanged();
}

QString AuthController::currentUsername() const {
    for (const UserProfile& profile : service_.profiles()) {
        if (profile.id == currentProfileId_) {
            return QString::fromUtf8(profile.username.data(),
                                     static_cast<qsizetype>(profile.username.size()));
        }
    }
    return {};
}

bool AuthController::initialPasswordSetupRequired() const {
    for (const UserProfile& profile : service_.profiles()) {
        if (profile.passwordSetupRequired) {
            return true;
        }
    }
    return false;
}

bool AuthController::passwordSetupRequiredFor(const QString& username) const {
    const QString requested = username.trimmed();
    for (const UserProfile& profile : service_.profiles()) {
        if (QString::fromUtf8(profile.username.data(), static_cast<qsizetype>(profile.username.size()))
                .compare(requested, Qt::CaseInsensitive) == 0) {
            return profile.passwordSetupRequired;
        }
    }
    return false;
}

QVariantList AuthController::profiles() const {
    QVariantList result;
    for (const UserProfile& profile : service_.profiles()) {
        result.push_back(QVariantMap{{QStringLiteral("id"), QVariant::fromValue<qlonglong>(profile.id)},
                                     {QStringLiteral("username"),
                                      QString::fromStdString(profile.username)},
                                     {QStringLiteral("passwordSetupRequired"),
                                      profile.passwordSetupRequired}});
    }
    return result;
}

bool AuthController::login(const QString& username, const QString& password) {
    const auto profileId = service_.authenticate(username.toUtf8().toStdString(),
                                                  password.toUtf8().toStdString());
    if (!profileId) {
        emit loginFailed(tr("Неправильне ім’я або пароль"));
        return false;
    }
    startSession(*profileId);
    return true;
}

bool AuthController::resumeSession(qlonglong profileId) {
    if (profileId <= 0) return false;
    for (const UserProfile& profile : service_.profiles()) {
        if (profile.id == profileId && !profile.passwordSetupRequired) {
            startSession(profile.id);
            return true;
        }
    }
    return false;
}

bool AuthController::createProfile(const QString& username, const QString& password) {
    const auto profileId = service_.createProfile(username.trimmed().toUtf8().toStdString(),
                                                   password.toUtf8().toStdString());
    if (!profileId) {
        emit loginFailed(tr("Не вдалося створити профіль. Перевірте ім’я й пароль"));
        return false;
    }
    emit profilesChanged();
    startSession(*profileId);
    return true;
}

bool AuthController::setInitialPassword(const QString& username, const QString& password) {
    const std::string requested = username.trimmed().toUtf8().toStdString();
    for (const UserProfile& profile : service_.profiles()) {
        if (profile.username == requested && profile.passwordSetupRequired &&
            service_.setInitialPassword(profile.id, password.toUtf8().toStdString())) {
            emit profilesChanged();
            startSession(profile.id);
            return true;
        }
    }
    emit loginFailed(tr("Не вдалося встановити пароль профілю"));
    return false;
}

bool AuthController::deleteAccount(const QString& password) {
    if (!authenticated_ || currentProfileId_ <= 0) {
        emit accountDeletionFailed(tr("No active account."));
        return false;
    }

    emit accountDeletionStarted();

    try {
        if (!service_.deleteProfile(
                currentProfileId_,
                password.toUtf8().toStdString()
            )) {
            emit accountDeletionFinished(false);
            emit accountDeletionFailed(tr("Incorrect password."));
            return false;
        }
    } catch (const std::exception& e) {
        qWarning() << "Account deletion failed:" << e.what();

        emit accountDeletionFinished(false);
        emit accountDeletionFailed(
            tr("Could not delete the account.")
        );

        return false;
    }

    logout();

    emit profilesChanged();
    emit accountDeletionFinished(true);

    return true;
}

void AuthController::logout() {
    if (!authenticated_) {
        return;
    }
    authenticated_ = false;
    currentProfileId_ = 0;
    emit authenticatedChanged();
    emit sessionEnded();
}

void AuthController::startSession(std::int64_t profileId) {
    currentProfileId_ = static_cast<qlonglong>(profileId);
    if (!authenticated_) {
        authenticated_ = true;
        emit authenticatedChanged();
    }
    emit sessionStarted(static_cast<qlonglong>(profileId));
}

} // namespace notebar
