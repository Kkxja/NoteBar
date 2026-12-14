#pragma once

#include <QObject>

#include "models/RetentionMode.h"

namespace notebar {

class RetentionController : public QObject {
    Q_OBJECT

    Q_PROPERTY(
        int mode
        READ mode
        WRITE setMode
        NOTIFY modeChanged
    )

public:
    explicit RetentionController(QObject* parent = nullptr)
        : QObject(parent) {}

    int mode() const noexcept {
        return static_cast<int>(mode_);
    }

    void setMode(int value) {
        if (profileId_ <= 0 || value < 0 || value > 3) {
            return;
        }

        const auto next = retentionModeFromInt(value);

        if (mode_ == next) {
            return;
        }

        mode_ = next;

        emit modeChanged();

        emit retentionRequested(
            profileId_,
            static_cast<int>(mode_)
        );
    }

    void loadProfile(
        qlonglong profileId,
        RetentionMode mode
    ) {
        profileId_ = profileId;
        mode_ = mode;

        emit modeChanged();
    }

    void clearProfile() {
        profileId_ = 0;
        mode_ = kDefaultRetentionMode;

        emit modeChanged();
    }

signals:
    void modeChanged();

    void retentionRequested(
        qlonglong profileId,
        int mode
    );

private:
    qlonglong profileId_ = 0;

    RetentionMode mode_ = kDefaultRetentionMode;
};

}