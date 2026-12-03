#include "PetWindow.hpp"
#include "PetPreferences.hpp"
#include "WindowPlacement.hpp"
#include "CharacterWidget.hpp"

#include <QApplication>
#include <QScreen>
#include <QSurfaceFormat>
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QTemporaryDir>
#include <QTimer>
#include <QMenu>
#include <QSlider>
#include <QtTest>
#include <QToolButton>
#include <QFrame>
#include <QLibrary>
#include <QSystemTrayIcon>
#ifdef Q_OS_LINUX
#include <QtGui/qguiapplication_platform.h>
#include <X11/Xlib.h>
#include <X11/extensions/shape.h>
#undef None
#undef Status
#endif

class PetWindowGeometryTests final : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void trayHideAndRestore()
    {
        PetWindow window;
        window.show();
        QTest::qWait(200);
        const QPoint position = window.pos();
        window.tray_ = new QSystemTrayIcon(&window);
        window.close();
        QVERIFY(!window.isVisible());
        window.handleCodexEvent(QStringLiteral("approval"), {}, QStringLiteral("tray-test"));
        QVERIFY(!window.noticeHost_->isVisible());
        QVERIFY(window.noticeHost_->findChildren<QFrame*>(QString(), Qt::FindDirectChildrenOnly).isEmpty());
        window.restoreFromTray();
        QVERIFY(window.isVisible());
        QCOMPARE(window.pos(), position);
        QCOMPARE(window.noticeHost_->findChildren<QFrame*>(QString(), Qt::FindDirectChildrenOnly).size(), 1);
        window.hideToTray();
        window.handleCodexEvent(QStringLiteral("completed"), {}, QStringLiteral("tray-test"));
        window.restoreFromTray();
        QTRY_VERIFY(window.noticeHost_->findChildren<QFrame*>(QString(), Qt::FindDirectChildrenOnly).isEmpty());
    }
    void renderLifecycleStability()
    {
        QWidget firstHost;
        QWidget secondHost;
        firstHost.resize(420, 600);
        secondHost.resize(420, 600);
        CharacterWidget character(&firstHost);
        firstHost.show();
        secondHost.show();
        for (int iteration = 0; iteration < 30; ++iteration)
        {
            QWidget* host = iteration % 2 ? &firstHost : &secondHost;
            character.setParent(host);
            character.resize(240 + (iteration % 4) * 50, 360 + (iteration % 4) * 75);
            character.show();
            host->showNormal();
            host->raise();
            QTest::qWait(150);
            QTRY_VERIFY_WITH_TIMEOUT(character.isValid(), 3000);
            character.refreshSilhouette();
            QVERIFY(!character.inputRegion().isEmpty());
            const QImage frame = character.grabFramebuffer();
            QVERIFY(!frame.isNull());
            QVERIFY(!CharacterWidget::insetSilhouette(frame).isEmpty());
            character.makeCurrent();
            QCOMPARE(character.context()->functions()->glGetError(), GLenum(GL_NO_ERROR));
            character.doneCurrent();
            character.hide();
            QTest::qWait(20);
        }
    }
#ifdef Q_OS_LINUX
    void nativeInputAndNotices()
    {
        auto* native = qGuiApp->nativeInterface<QNativeInterface::QX11Application>();
        if (!native)
            QSKIP("Requires X11/XWayland");
        QLibrary xtest(QStringLiteral("libXtst.so.6"));
        using Motion = int (*)(Display*, int, int, int, unsigned long);
        using Button = int (*)(Display*, unsigned int, int, unsigned long);
        auto motion = reinterpret_cast<Motion>(xtest.resolve("XTestFakeMotionEvent"));
        auto button = reinterpret_cast<Button>(xtest.resolve("XTestFakeButtonEvent"));
        QVERIFY(motion && button);
        Display* display = native->display();
        const QPoint originalCursor = QCursor::pos();
        const auto click = [&](QWidget* widget, QPoint local) {
            const QPoint global = widget->mapToGlobal(local);
            const qreal ratio = widget->devicePixelRatioF();
            motion(display, -1, qRound(global.x() * ratio), qRound(global.y() * ratio), 0);
            XFlush(display);
            QTest::qWait(80);
            button(display, 1, True, 0);
            button(display, 1, False, 0);
            XFlush(display);
            QTest::qWait(150);
        };
        QToolButton backdrop;
        backdrop.setWindowFlags(Qt::Tool | Qt::FramelessWindowHint | Qt::X11BypassWindowManagerHint);
        backdrop.setGeometry(QGuiApplication::primaryScreen()->availableGeometry());
        backdrop.show();
        QVERIFY(QTest::qWaitForWindowExposed(&backdrop));
        QSignalSpy behindClicks(&backdrop, &QToolButton::clicked);
        PetWindow window;
        window.usageEnabled_ = false;
        window.petLocked_ = false;
        window.show();
        window.move(backdrop.pos() + QPoint(100, 180));
        window.raise();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QSignalSpy petClicks(window.character_, &CharacterWidget::clicked);
        for (int scale : {75, 30, 100})
        {
            window.setWindowScale(scale);
            QTest::qWait(700);
            window.character_->refreshSilhouette();
            QTest::qWait(100);
            QVERIFY(!window.character_->inputRegion().isEmpty());
            int count = 0;
            int ordering = 0;
            XRectangle* rectangles = XShapeGetRectangles(display, window.winId(), ShapeInput, &count, &ordering);
            QVERIFY(rectangles);
            QRegion nativeRegion;
            for (int index = 0; index < count; ++index)
                nativeRegion += QRect(rectangles[index].x, rectangles[index].y,
                    rectangles[index].width, rectangles[index].height);
            XFree(rectangles);
            QVERIFY(!nativeRegion.isEmpty());
            QVERIFY(!nativeRegion.contains(QPoint(0, 0)));
            int boundingShaped = 0;
            int clipShaped = 0;
            int boundingX = 0, boundingY = 0, clipX = 0, clipY = 0;
            unsigned int boundingWidth = 0, boundingHeight = 0, clipWidth = 0, clipHeight = 0;
            QVERIFY(XShapeQueryExtents(display, window.winId(), &boundingShaped,
                &boundingX, &boundingY, &boundingWidth, &boundingHeight,
                &clipShaped, &clipX, &clipY, &clipWidth, &clipHeight));
            QVERIFY(!boundingShaped);
            const int beforeBehind = behindClicks.count();
            click(&window, QPoint(1, 1));
            QCOMPARE(behindClicks.count(), beforeBehind + 1);
            const QPoint center = window.character_->inputRegion().boundingRect().center();
            QVERIFY(window.character_->acceptsPointer(center));
            const int beforePet = petClicks.count();
            click(window.character_, center);
            QCOMPARE(petClicks.count(), beforePet + 1);
            for (const QString& placement : {QStringLiteral("above"), QStringLiteral("left")})
            {
                window.noticePlacement_ = placement;
                window.addNotice(QStringLiteral("done"), QStringLiteral("任务完成"), true);
                QTest::qWait(200);
                const QPoint expected = window.noticeHost_->pos();
                const QRect pet = window.frameGeometry();
                QPoint requested(pet.left(), placement == QStringLiteral("left")
                    ? pet.top() + qRound(55.0 * scale / 100)
                    : pet.top() + qRound(60.0 * scale / 100) - window.noticeHost_->height());
                if (placement == QStringLiteral("left"))
                    requested.setX(pet.left() - window.noticeHost_->width() + qRound(130.0 * scale / 100));
                const QRect area = window.screen()->availableGeometry();
                requested.setX(std::max(requested.x(), area.left()));
                requested.setY(std::max(requested.y(), area.top()));
                QCOMPARE(expected, requested);
                window.positionNoticeHost();
                QTest::qWait(150);
                QCOMPARE(window.noticeHost_->pos(), expected);
                auto* close = window.noticeHost_->findChild<QToolButton*>(QStringLiteral("noticeClose"));
                QVERIFY(close && close->isVisible());
                QSignalSpy closed(close, &QToolButton::clicked);
                window.saveCompositeForTesting(QDir::tempPath() + QStringLiteral("/whalemaid-fixed-%1-%2.png").arg(scale).arg(placement));
                click(close, close->rect().center());
                QCOMPARE(closed.count(), 1);
                QTRY_VERIFY(!window.noticeHost_->isVisible());
            }
        }
        window.setWindowScale(50);
        QTest::qWait(700);
        const QPoint start = window.character_->mapToGlobal(window.character_->inputRegion().boundingRect().center());
        const qreal ratio = window.devicePixelRatioF();
        const auto movePointer = [&](QPoint position) {
            motion(display, -1, qRound(position.x() * ratio), qRound(position.y() * ratio), 0);
            XFlush(display);
            QTest::qWait(100);
        };
        movePointer(start);
        button(display, 1, True, 0);
        XFlush(display);
        QTest::qWait(80);
        const QPoint origin = window.pos();
        movePointer(start + QPoint(25, 0));
        movePointer(start + QPoint(300, 0));
        QVERIFY(window.character_->pointerHeld());
        QCOMPARE(window.pos(), origin + QPoint(300, 0));
        button(display, 1, False, 0);
        XFlush(display);
        QTest::qWait(100);
        QVERIFY(!window.character_->pointerHeld());
        QVERIFY(!window.windowDragActive_);
        window.noticePlacement_ = QStringLiteral("above");
        window.addNotice(QStringLiteral("thinking"), QStringLiteral("思考中"), false);
        QTest::qWait(200);
        QVERIFY(window.noticeHost_->isVisible());
        QVERIFY(!window.noticeHost_->findChild<QToolButton*>(QStringLiteral("noticeClose")));
        const QPoint noticeOrigin = window.noticeHost_->pos();
        window.move(window.pos() + QPoint(15, 15));
        QTest::qWait(150);
        QCOMPARE(window.noticeHost_->pos(), noticeOrigin + QPoint(15, 15));
        window.saveCompositeForTesting(QDir::tempPath() + QStringLiteral("/whalemaid-fixed-thinking.png"));
        window.addNotice(QStringLiteral("completed"), QStringLiteral("任务完成"), true);
        window.addNotice(QStringLiteral("failed"), QStringLiteral("任务失败"), true);
        QTest::qWait(700);
        QCOMPARE(window.noticeHost_->findChildren<QToolButton*>().size(), 2);
        for (int remaining = 2; remaining > 0; --remaining)
        {
            auto* close = window.noticeHost_->findChild<QToolButton*>(QStringLiteral("noticeClose"));
            QVERIFY(close && close->isVisible());
            QSignalSpy closed(close, &QToolButton::clicked);
            click(close, close->rect().center());
            QCOMPARE(closed.count(), 1);
            QCOMPARE(window.noticeHost_->findChildren<QToolButton*>().size(), remaining - 1);
        }
        QTRY_VERIFY(!window.noticeHost_->isVisible());
        QCursor::setPos(originalCursor);
    }
#endif
    void repeatedShrinkKeepsTopLeft()
    {
        PetWindow window;
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        const QRect area = window.screen()->availableGeometry();
        window.move(area.topLeft() + QPoint(20, area.height() - 120));
        window.setWindowScale(100);
        QTest::qWait(200);
        const QPoint anchor = window.pos();
        for (int cycle = 0; cycle < 3; ++cycle)
        {
            window.setWindowScale(100);
            window.beginWindowScale();
            for (int percent = 99; percent >= 15; --percent)
            {
                window.applyWindowScale(percent, false);
                QTest::qWait(5);
                QCOMPARE(window.pos(), anchor);
            }
            window.endWindowScale();
            QTest::qWait(200);
            QCOMPARE(window.pos(), anchor);
        }
    }

    void dragCannotLeaveSidesOrTop()
    {
        PetWindow window;
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        const QRect area = window.screen()->availableGeometry();
        window.setWindowScale(50);
        window.move(area.topLeft() + QPoint(100, 100));
        window.beginWindowDrag(window.pos() + QPoint(20, 20));
        window.continueWindowDrag(area.topLeft() - QPoint(500, 500));
        QTest::qWait(50);
        QCOMPARE(window.pos(), WindowPlacement::clampToVisibleArea(
            area.topLeft() - QPoint(520, 520), window.size(), area));
        window.continueWindowDrag(area.bottomRight() + QPoint(500, 500));
        QTest::qWait(50);
        QCOMPARE(window.pos(), WindowPlacement::clampToVisibleArea(
            area.bottomRight() + QPoint(480, 480), window.size(), area));
        window.endWindowDrag();
    }

    void missingDisplayRestoresRelativePosition()
    {
        PetWindow window;
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        window.positionScreenName_ = QStringLiteral("disconnected-test-display");
        window.relativePosition_ = QPointF(0.4, 0.9);
        window.restoreScreenPosition();
        QTest::qWait(200);
        const QRect area = QGuiApplication::primaryScreen()->availableGeometry();
        const QPoint expected = WindowPlacement::clampToVisibleArea(
            WindowPlacement::positionFromRelative(QPointF(0.4, 0.9), area), window.size(), area);
        QCOMPARE(window.pos(), expected);
        window.savePreferences();
        const auto preferences = PetPreferences::load();
        QVERIFY(preferences.hasRelativePosition);
        QCOMPARE(preferences.screenName, QGuiApplication::primaryScreen()->name());
    }

    void menuShrinkKeepsTopLeft()
    {
        PetWindow window;
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        const QRect area = window.screen()->availableGeometry();
        window.move(area.topLeft() + QPoint(40, area.height() - 100));
        window.setWindowScale(75);
        QTest::qWait(200);
        const QPoint anchor = window.pos();
        bool stable = true;
        bool sliderFound = false;
        QTimer::singleShot(100, &window, [&]() {
            auto* menu = qobject_cast<QMenu*>(QApplication::activePopupWidget());
            if (!menu)
                return;
            QMenu* scaleMenu = menu->actions().first()->menu();
            QSlider* slider = scaleMenu->findChild<QSlider*>();
            if (slider)
            {
                sliderFound = true;
                scaleMenu->popup(area.topLeft() + QPoint(100, 100));
                for (int percent = 74; percent >= 15; --percent)
                {
                    slider->setValue(percent);
                    QTest::qWait(20);
                    stable = stable && window.pos() == anchor;
                }
                QMetaObject::invokeMethod(slider, "sliderReleased", Qt::DirectConnection);
                scaleMenu->close();
            }
            menu->close();
        });
        QTimer::singleShot(15000, &window, []() {
            for (QWidget* widget : QApplication::topLevelWidgets())
                if (auto* menu = qobject_cast<QMenu*>(widget))
                    menu->close();
        });
        window.showContextMenu(area.center());
        QVERIFY(sliderFound);
        QVERIFY(stable);
        QCOMPARE(window.pos(), anchor);
    }
};

int main(int argc, char* argv[])
{
    QSurfaceFormat format;
    format.setVersion(2, 1);
    format.setAlphaBufferSize(8);
    QSurfaceFormat::setDefaultFormat(format);
    QByteArray isolation("--live2d-only");
    QList<char*> arguments;
    for (int index = 0; index < argc; ++index)
        arguments.append(argv[index]);
    arguments.append(isolation.data());
    arguments.append(nullptr);
    int appCount = argc + 1;
    QApplication app(appCount, arguments.data());
    QDir::setCurrent(QCoreApplication::applicationDirPath());
    app.setQuitOnLastWindowClosed(false);
    QTemporaryDir temporary;
    if (!temporary.isValid())
        return 2;
    qputenv("WHALEMAID_TEST_SETTINGS_REGISTRY", (temporary.path() + "/settings.ini").toUtf8());
    qputenv("WHALEMAID_TEST_STATE_DIRECTORY", temporary.path().toUtf8());
    PetWindowGeometryTests tests;
    return QTest::qExec(&tests, argc, argv);
}

#include "PetWindowGeometryTests.moc"
