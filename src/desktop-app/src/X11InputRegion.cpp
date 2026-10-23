#include "X11InputRegion.hpp"
#include "CharacterWidget.hpp"

#include <QGuiApplication>
#include <QTimer>
#include <QtGui/qguiapplication_platform.h>
#include <cmath>
#include <vector>
#include <X11/Xlib.h>
#include <X11/extensions/shape.h>

void installX11InputRegion(QWidget* window, CharacterWidget* character)
{
    auto* native = qGuiApp->nativeInterface<QNativeInterface::QX11Application>();
    if (!native)
        return;
    Display* display = native->display();
    int eventBase = 0;
    int errorBase = 0;
    int major = 0;
    int minor = 0;
    if (!XShapeQueryExtension(display, &eventBase, &errorBase)
        || !XShapeQueryVersion(display, &major, &minor)
        || (major == 1 && minor < 1))
    {
        qWarning("X11 Shape 1.1 is required for pet click-through");
        return;
    }
    auto* timer = new QTimer(window);
    timer->setInterval(50);
    QObject::connect(timer, &QTimer::timeout, window,
        [window, character, display, previous = QRegion(), previousId = WId(0),
         previousRatio = qreal(0)]() mutable {
            if (!window->isVisible() || character->pointerHeld())
                return;
            const QRegion region = character->inputRegion().translated(character->mapTo(window, QPoint()));
            const WId id = window->winId();
            const qreal ratio = window->devicePixelRatioF();
            if (region == previous && id == previousId && ratio == previousRatio)
                return;
            std::vector<XRectangle> rectangles;
            for (const QRect& rect : region)
            {
                const int left = std::ceil(rect.left() * ratio);
                const int top = std::ceil(rect.top() * ratio);
                const int right = std::floor((rect.right() + 1) * ratio);
                const int bottom = std::floor((rect.bottom() + 1) * ratio);
                if (right > left && bottom > top)
                    rectangles.push_back({static_cast<short>(left), static_cast<short>(top),
                        static_cast<unsigned short>(right - left), static_cast<unsigned short>(bottom - top)});
            }
            XShapeCombineRectangles(display, id, ShapeInput, 0, 0, rectangles.data(),
                static_cast<int>(rectangles.size()), ShapeSet, Unsorted);
            XFlush(display);
            previous = region;
            previousId = id;
            previousRatio = ratio;
        });
    timer->start();
}
