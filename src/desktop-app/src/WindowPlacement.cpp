#include "WindowPlacement.hpp"

#include <algorithm>

QPoint WindowPlacement::requestedTopLeft(
    const QPoint& globalPointer,
    const QPoint& pointerToWindowOffset)
{
    return globalPointer - pointerToWindowOffset;
}

QPoint WindowPlacement::clampToVisibleArea(
    const QPoint& requested,
    const QSize& windowSize,
    const QRect& virtualArea)
{
    if (!virtualArea.isValid() || windowSize.isEmpty())
    {
        return requested;
    }

    // Keep at least one third on screen at the top and lateral edges.
    // Keep 11.5% visible at the bottom: half the previous 23% head-bow limit.
    // Round upward to retain at least one pixel, including at small UI scales.
    const int visibleX = (windowSize.width() + 2) / 3;
    const int visibleTop = (windowSize.height() + 2) / 3;
    const int visibleBottom = (windowSize.height() * 23 + 199) / 200;
    const int minimumX = virtualArea.left() - windowSize.width() + visibleX;
    const int maximumX = virtualArea.right() - visibleX + 1;
    const int minimumY = virtualArea.top() - windowSize.height() + visibleTop;
    const int maximumY = virtualArea.bottom() - visibleBottom + 1;

    return {
        std::clamp(requested.x(), minimumX, maximumX),
        std::clamp(requested.y(), minimumY, maximumY)
    };
}

QPointF WindowPlacement::relativePosition(const QPoint& position, const QRect& area)
{
    if (!area.isValid())
        return {};
    return {double(position.x() - area.x()) / area.width(),
            double(position.y() - area.y()) / area.height()};
}

QPoint WindowPlacement::positionFromRelative(const QPointF& relative, const QRect& area)
{
    return area.topLeft() + QPoint(qRound(relative.x() * area.width()),
                                  qRound(relative.y() * area.height()));
}
