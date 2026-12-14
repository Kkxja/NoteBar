#pragma once

#include <QObject>
#include <QSettings>
#include <QCoreApplication>
#include <QDir>
#include <QString>

namespace notebar {

class StartupController final : public QObject {
    Q_OBJECT

    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY enabledChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)

public:
    explicit StartupController(QObject* parent = nullptr)
        : QObject(parent) {}

    bool enabled() const {
#ifdef Q_OS_WIN
        QSettings registry(registryPath(), QSettings::NativeFormat);
        return registry.contains(QStringLiteral("NoteBar"));
#else
        return false;
#endif
    }

    QString error() const {
        return error_;
    }

    void setEnabled(bool value) {
#ifdef Q_OS_WIN
        QSettings registry(registryPath(), QSettings::NativeFormat);

        if (value) {
            const QString path = QDir::toNativeSeparators(
                QCoreApplication::applicationFilePath()
            );

            registry.setValue(
                QStringLiteral("NoteBar"),
                QStringLiteral("\"%1\"").arg(path)
            );
        } else {
            registry.remove(QStringLiteral("NoteBar"));
        }

        registry.sync();

        if (registry.status() != QSettings::NoError) {
            error_ = QStringLiteral("Could not change Windows startup settings.");
        } else {
            error_.clear();
        }

        emit errorChanged();
        emit enabledChanged();
#else
        Q_UNUSED(value);
#endif
    }

signals:
    void enabledChanged();
    void errorChanged();

private:
    QString error_;

    static QString registryPath() {
        return QStringLiteral(
            "HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run"
        );
    }
};

}