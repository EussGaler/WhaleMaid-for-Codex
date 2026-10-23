#pragma once

#include <QPoint>
#include <QString>

struct PetPreferencesData
{
    int scalePercent = 75;
    bool locked = false;
    bool usageEnabled = true;
    QString noticePlacement = QStringLiteral("above");
    bool hasPosition = false;
    QPoint topLeft;
    QString screenName;
    bool hasScreenOffset = false;
    QPoint screenOffset;
    bool hasRelativePosition = false;
    QPointF relativePosition;
};

namespace PetPreferences
{
[[nodiscard]] PetPreferencesData load();
bool save(const PetPreferencesData& preferences);
}
