#pragma once

#include <QPoint>
#include <QRect>
#include <QSize>

namespace WindowPlacement
{
[[nodiscard]] QPointF relativePosition(const QPoint& position, const QRect& area);
[[nodiscard]] QPoint positionFromRelative(const QPointF& relative, const QRect& area);
[[nodiscard]] QPoint requestedTopLeft(
    const QPoint& globalPointer,
    const QPoint& pointerToWindowOffset);

[[nodiscard]] QPoint clampToVisibleArea(
    const QPoint& requested,
    const QSize& windowSize,
    const QRect& virtualArea);
}
