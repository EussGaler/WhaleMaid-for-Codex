#include "PetWindow.hpp"
#include <QSystemTrayIcon>
#include <QIcon>
#include <QStyle>

#include "CharacterWidget.hpp"
#include "UsagePanel.hpp"
#include "CodexActivityWatcher.hpp"
#include "CodexStatusBridge.hpp"
#include "PetPreferences.hpp"
#include "PlatformPaths.hpp"
#include "StartupSettings.hpp"
#include "WindowPlacement.hpp"
#ifdef Q_OS_LINUX
#include "X11InputRegion.hpp"
#endif

#include <QApplication>
#include <QCursor>
#include <QEventLoop>
#include <QResizeEvent>
#include <QCloseEvent>
#include <QCheckBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFrame>
#include <QFile>
#include <QFontDatabase>
#include <QGraphicsOpacityEffect>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLibrary>
#include <QShowEvent>
#include <QProxyStyle>
#include <QImage>
#include <QMenu>
#include <QMessageBox>
#include <QMoveEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QScreen>
#include <QSignalBlocker>
#include <QSlider>
#include <QVBoxLayout>
#include <QToolButton>
#include <QTimer>
#include <QWidgetAction>
#include <QWindow>

#include <algorithm>
#include <cmath>
#include <limits>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace
{
class MenuSurfaceStyle final : public QProxyStyle
{
public:
    MenuSurfaceStyle() : QProxyStyle(QStringLiteral("Fusion")) {}
    void drawPrimitive(PrimitiveElement element, const QStyleOption* option,
                       QPainter* painter, const QWidget* widget = nullptr) const override
    {
        if (element == PE_PanelMenu || element == PE_FrameMenu) return;
        QProxyStyle::drawPrimitive(element,option,painter,widget);
    }
};
class RoundedMenu final : public QMenu
{
public:
    explicit RoundedMenu(QWidget* parent = nullptr) : QMenu(parent)
    {
        setWindowFlag(Qt::NoDropShadowWindowHint);
        setWindowFlag(Qt::FramelessWindowHint);
        setAttribute(Qt::WA_TranslucentBackground);
        auto* surfaceStyle = new MenuSurfaceStyle();
        surfaceStyle->setParent(this);
        setStyle(surfaceStyle);
    }
protected:
    void updateNativeShape()
    {
#ifdef Q_OS_WIN
        const HWND handle = reinterpret_cast<HWND>(winId());
        // Qt's Popup window can retain a native drop-shadow outside the
        // translucent painter surface. Neither QSS nor QWidget::grab sees it.
        const LONG_PTR classStyle = GetClassLongPtr(handle,GCL_STYLE);
        if (classStyle & CS_DROPSHADOW)
            SetClassLongPtr(handle,GCL_STYLE,classStyle & ~CS_DROPSHADOW);
        using SetAttribute = HRESULT(WINAPI*)(HWND,DWORD,LPCVOID,DWORD);
        static QLibrary dwm(QStringLiteral("dwmapi"));
        static const auto setAttribute = reinterpret_cast<SetAttribute>(dwm.resolve("DwmSetWindowAttribute"));
        if (setAttribute) {
            const int disabled = 1; // DWMNCRP_DISABLED
            setAttribute(handle,2,&disabled,sizeof(disabled)); // DWMWA_NCRENDERING_POLICY
        }
#endif
    }
    void resizeEvent(QResizeEvent* event) override
    {
        QMenu::resizeEvent(event);
        updateNativeShape();
    }
    void showEvent(QShowEvent* event) override
    {
        QMenu::showEvent(event);
        updateNativeShape();
    }
    void paintEvent(QPaintEvent* event) override
    {
        {
            QPainter painter(this);
            painter.setRenderHint(QPainter::Antialiasing);
            painter.setPen(QPen(QColor("#C7D6FA"), 1));
            painter.setBrush(QColor("#F7F9FF"));
            painter.drawRoundedRect(QRectF(rect()).adjusted(0.5,0.5,-0.5,-0.5),14,14);
        }
        QMenu::paintEvent(event);
    }
};
constexpr int BaseWindowWidth = 520;
constexpr int BaseWindowHeight = 720;
constexpr int DefaultWindowScalePercent = 75;
constexpr int BaseNoticeBubbleWidth = 200;
constexpr int BaseNoticeCloseGutter = 24;
constexpr int BaseNoticeWidth = BaseNoticeBubbleWidth + BaseNoticeCloseGutter;
constexpr int BaseNoticeHeight = 98;
constexpr int MinimumNoticeScalePercent = 30;
constexpr int BaseOuterMargin = 12;
// The Live2D canvas contains transparent padding around the visible model.
// These offsets let the thought-bubble tail use that padding so the cards sit
// close to the character without covering the artwork.
constexpr int BaseNoticePetOverlap = 60;
constexpr int BaseNoticeSideOverlap = 130;
constexpr int BaseNoticeSideTopOffset = 55;

int scaledPixels(const int basePixels, const int percent, const int minimum = 1)
{
    return std::max(
        minimum,
        static_cast<int>(std::lround(
            static_cast<double>(basePixels) * percent / 100.0)));
}

QSize scaledWindowSize(const int percent)
{
    const double scale = static_cast<double>(percent) / 100.0;
    return {
        static_cast<int>(std::lround(BaseWindowWidth * scale)),
        static_cast<int>(std::lround(BaseWindowHeight * scale))};
}

QColor noticeFill(const QString& kind)
{
    if (kind == QStringLiteral("completed"))
    {
        return QColor(QStringLiteral("#F0FAF2"));
    }
    if (kind == QStringLiteral("failed"))
    {
        return QColor(QStringLiteral("#FFF1F2"));
    }
    if (kind == QStringLiteral("approval"))
    {
        return QColor(QStringLiteral("#FFF6E8"));
    }
    return QColor(Qt::white);
}

class ThoughtBubbleCard final : public QFrame
{
public:
    ThoughtBubbleCard(
        const QString& kind,
        const QString& title,
        const QString& fontFamily,
        const bool persistent,
        QWidget* parent)
        : QFrame(parent)
        , kind_(kind)
        , fontFamily_(fontFamily)
    {
        setObjectName(QStringLiteral("noticeCard"));
        setProperty("kind", kind);
        setProperty("persistent", persistent);
        setProperty("fading", false);
        setAttribute(Qt::WA_TranslucentBackground);
        setAutoFillBackground(false);

        row_ = new QHBoxLayout(this);
        title_ = new QLabel(title, this);
        title_->setObjectName(QStringLiteral("noticeTitle"));
        title_->setAlignment(Qt::AlignCenter);
        row_->addWidget(title_, 1, Qt::AlignCenter);

        if (persistent)
        {
            close_ = new QToolButton(this);
            close_->setObjectName(QStringLiteral("noticeClose"));
            close_->setText(QStringLiteral("×"));
            close_->setToolTip(QStringLiteral("关闭提示"));
            close_->setCursor(Qt::PointingHandCursor);
            close_->setFocusPolicy(Qt::NoFocus);
        }
    }

    void setVisualScale(const int petScalePercent)
    {
        const int scale = std::max(MinimumNoticeScalePercent, petScalePercent);
        setFixedSize(
            scaledPixels(BaseNoticeWidth, scale),
            scaledPixels(BaseNoticeHeight, scale));

        row_->setContentsMargins(
            scaledPixels(18, scale, 6),
            scaledPixels(10, scale, 3),
            scaledPixels(18 + BaseNoticeCloseGutter, scale, 13),
            scaledPixels(28, scale, 8));
        row_->setSpacing(0);

        QFont titleFont = fontFamily_.isEmpty()
            ? QApplication::font()
            : QFont(fontFamily_);
        titleFont.setPixelSize(scaledPixels(29, scale, 10));
        title_->setFont(titleFont);
        title_->setStyleSheet(QStringLiteral("color: #11131a; background: transparent;"));

        if (close_)
        {
            QFont closeFont = QApplication::font();
            closeFont.setPixelSize(scaledPixels(18, scale));
            closeFont.setBold(true);
            close_->setFont(closeFont);
            const int closeSize = scaledPixels(22, scale);
            close_->setFixedSize(closeSize, closeSize);
            close_->setStyleSheet(QStringLiteral(
                "QToolButton { color: #11131a; background: transparent; border: none; padding: 0; }"
                "QToolButton:hover { background: rgba(17, 19, 26, 20); border-radius: 8px; }"));
            const int bubbleWidth = scaledPixels(BaseNoticeBubbleWidth, scale);
            const int cloudRight = static_cast<int>(std::ceil(bubbleWidth * 0.96));
            const int closeCenter = cloudRight + scaledPixels(5, scale);
            close_->move(
                closeCenter - closeSize / 2,
                scaledPixels(13, scale));
            close_->raise();
        }
        update();
    }

    [[nodiscard]] QToolButton* closeButton() const
    {
        return close_;
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);

        const qreal widthValue = static_cast<qreal>(width());
        const qreal heightValue = static_cast<qreal>(height());
        const qreal bubbleWidth = widthValue
            * static_cast<qreal>(BaseNoticeBubbleWidth)
            / static_cast<qreal>(BaseNoticeWidth);
        const qreal stroke = std::max<qreal>(1.25, bubbleWidth / 150.0);

        QPainterPath cloud;
        cloud.moveTo(bubbleWidth * 0.50, heightValue * 0.10);
        cloud.cubicTo(bubbleWidth * 0.57, heightValue * 0.06,
                      bubbleWidth * 0.64, heightValue * 0.08,
                      bubbleWidth * 0.68, heightValue * 0.18);
        cloud.cubicTo(bubbleWidth * 0.76, heightValue * 0.12,
                      bubbleWidth * 0.86, heightValue * 0.18,
                      bubbleWidth * 0.84, heightValue * 0.30);
        cloud.cubicTo(bubbleWidth * 0.95, heightValue * 0.32,
                      bubbleWidth * 0.96, heightValue * 0.44,
                      bubbleWidth * 0.91, heightValue * 0.50);
        cloud.cubicTo(bubbleWidth * 0.94, heightValue * 0.60,
                      bubbleWidth * 0.81, heightValue * 0.72,
                      bubbleWidth * 0.72, heightValue * 0.65);
        cloud.cubicTo(bubbleWidth * 0.65, heightValue * 0.78,
                      bubbleWidth * 0.56, heightValue * 0.76,
                      bubbleWidth * 0.50, heightValue * 0.68);
        cloud.cubicTo(bubbleWidth * 0.44, heightValue * 0.76,
                      bubbleWidth * 0.35, heightValue * 0.78,
                      bubbleWidth * 0.28, heightValue * 0.65);
        cloud.cubicTo(bubbleWidth * 0.19, heightValue * 0.72,
                      bubbleWidth * 0.06, heightValue * 0.60,
                      bubbleWidth * 0.09, heightValue * 0.50);
        cloud.cubicTo(bubbleWidth * 0.04, heightValue * 0.44,
                      bubbleWidth * 0.05, heightValue * 0.32,
                      bubbleWidth * 0.16, heightValue * 0.30);
        cloud.cubicTo(bubbleWidth * 0.14, heightValue * 0.18,
                      bubbleWidth * 0.24, heightValue * 0.12,
                      bubbleWidth * 0.32, heightValue * 0.18);
        cloud.cubicTo(bubbleWidth * 0.36, heightValue * 0.08,
                      bubbleWidth * 0.43, heightValue * 0.06,
                      bubbleWidth * 0.50, heightValue * 0.10);
        cloud.closeSubpath();

        QPen outline(QColor(QStringLiteral("#11131A")), stroke);
        outline.setCapStyle(Qt::RoundCap);
        outline.setJoinStyle(Qt::RoundJoin);
        painter.setPen(outline);
        painter.setBrush(noticeFill(kind_));
        painter.drawPath(cloud);

        painter.drawEllipse(
            QRectF(bubbleWidth * 0.25, heightValue * 0.79,
                   heightValue * 0.12, heightValue * 0.12));
        painter.drawEllipse(
            QRectF(bubbleWidth * 0.34, heightValue * 0.93,
                   heightValue * 0.065, heightValue * 0.065));
    }

private:
    QString kind_;
    QString fontFamily_;
    QHBoxLayout* row_ = nullptr;
    QLabel* title_ = nullptr;
    QToolButton* close_ = nullptr;
};
}

PetWindow::PetWindow(QWidget* parent)
    : QWidget(parent)
    , state_(this)
{
    setWindowTitle(QStringLiteral("WhaleMaid-for-Codex v1.5.0"));
    QTimer::singleShot(0, this, &PetWindow::setupTray);
    setWindowFlags(Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::Tool);
#ifdef Q_OS_LINUX
    setWindowFlag(Qt::X11BypassWindowManagerHint);
#endif
    setAttribute(Qt::WA_TranslucentBackground);
    windowScalePercent_ = DefaultWindowScalePercent;
    setFixedSize(scaledWindowSize(windowScalePercent_));
    setFocusPolicy(Qt::StrongFocus);

    buildUi();
    updateScaledUiMetrics();
    loadAssets();
    connectInteractions();
    character_->setCharacterPixmap(pixmaps_.value(QStringLiteral("idle")));
    restorePreferences();
#ifdef Q_OS_LINUX
    installX11InputRegion(this, character_);
#endif
#ifdef Q_OS_WIN
    auto* inputTimer = new QTimer(this);
    inputTimer->setInterval(16);
    connect(inputTimer, &QTimer::timeout, this, [this]() {
        if (!isVisible()) return;
        const bool passThrough = !character_->pointerHeld()
            && !character_->acceptsPointer(character_->mapFromGlobal(QCursor::pos()));
        const HWND handle = reinterpret_cast<HWND>(winId());
        const LONG_PTR style = GetWindowLongPtr(handle, GWL_EXSTYLE);
        const LONG_PTR desired = passThrough ? style | WS_EX_TRANSPARENT : style & ~WS_EX_TRANSPARENT;
        if (style != desired) SetWindowLongPtr(handle, GWL_EXSTYLE, desired);
    });
    inputTimer->start();
#endif
    rememberScreenPosition();
    screenChangeTimer_ = new QTimer(this);
    screenChangeTimer_->setSingleShot(true);
    screenChangeTimer_->setInterval(150);
    connect(screenChangeTimer_, &QTimer::timeout, this, &PetWindow::restoreScreenPosition);
    for (QScreen* screen : QGuiApplication::screens())
        watchScreen(screen);
    connect(qApp, &QGuiApplication::screenAdded, this, [this](QScreen* screen) {
        watchScreen(screen);
        screenChangeTimer_->start();
    });
    connect(qApp, &QGuiApplication::screenRemoved, this, [this]() {
        screenChangeTimer_->start();
    });
    QTimer::singleShot(0, this, [this]() {
        if (windowHandle())
            connect(windowHandle(), &QWindow::screenChanged, this, [this](QScreen* screen) {
                if (!windowDragActive_ && !windowScaleActive_ && !restoringScreenPosition_)
                {
                    if (screen && !screenChangeTimer_->isActive())
                        positionScreenName_ = screen->name();
                    screenChangeTimer_->start();
                }
            });
    });
#ifdef Q_OS_WIN
    // Explorer and fullscreen applications can reorder the topmost band.
    // Reassert stacking without activating the pet or changing its position.
    auto* recoveryTimer = new QTimer(this);
    recoveryTimer->setInterval(750);
    connect(recoveryTimer, &QTimer::timeout, this, [this]() {
        if (!isVisible() || isMinimized() || QApplication::activeModalWidget()
            || QApplication::activePopupWidget())
            return;
        const HWND pet = reinterpret_cast<HWND>(winId());
        const HWND foreground = GetForegroundWindow();
        DWORD foregroundProcess = 0;
        GetWindowThreadProcessId(foreground, &foregroundProcess);
        RECT bounds{};
        MONITORINFO monitor{sizeof(MONITORINFO)};
        wchar_t className[128]{};
        GetClassNameW(foreground, className, 128);
        const bool shell = wcscmp(className, L"Shell_TrayWnd") == 0
            || wcscmp(className, L"Shell_SecondaryTrayWnd") == 0
            || wcscmp(className, L"Progman") == 0
            || wcscmp(className, L"WorkerW") == 0;
        if (!shell && foregroundProcess != GetCurrentProcessId()
            && GetWindowRect(foreground, &bounds)
            && GetMonitorInfoW(MonitorFromWindow(pet, MONITOR_DEFAULTTONEAREST), &monitor)
            && bounds.left <= monitor.rcMonitor.left
            && bounds.top <= monitor.rcMonitor.top
            && bounds.right >= monitor.rcMonitor.right
            && bounds.bottom >= monitor.rcMonitor.bottom)
            return;
        SetWindowPos(pet, HWND_TOPMOST, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        if (noticeHost_->isVisible())
            SetWindowPos(reinterpret_cast<HWND>(noticeHost_->winId()), HWND_TOPMOST,
                         0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        // Refresh both the GL child and the transparent top-level compositor.
        character_->update();
        update();
    });
    recoveryTimer->start();
#endif
}

PetWindow::~PetWindow()
{
    delete usagePanel_;
    delete noticeHost_;
    noticeHost_ = nullptr;
}

void PetWindow::buildUi()
{
    usagePanel_ = new UsagePanel();
    auto* quotaPositionTimer = new QTimer(this);
    quotaPositionTimer->setInterval(100);
    connect(quotaPositionTimer, &QTimer::timeout, this, &PetWindow::positionUsagePanel);
    quotaPositionTimer->start();
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(12, 12, 12, 8);
    layout->setSpacing(0);

    // Keep status cards in their own native window. Resizing an ancestor of a
    // QOpenGLWidget recreates its backing buffer and causes a one-frame flash.
    // A sibling tool window lets cards change size without touching Live2D.
    Qt::WindowFlags noticeWindowFlags =
        Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint;
#ifndef Q_OS_WIN
    noticeWindowFlags |= Qt::WindowDoesNotAcceptFocus;
#endif
#ifdef Q_OS_LINUX
    noticeWindowFlags |= Qt::X11BypassWindowManagerHint;
#endif
    noticeHost_ = new QWidget(nullptr, noticeWindowFlags);
    noticeHost_->setObjectName(QStringLiteral("noticeHost"));
    noticeHost_->setAttribute(Qt::WA_TranslucentBackground);
    noticeHost_->setAttribute(Qt::WA_ShowWithoutActivating);
    noticeHost_->setFocusPolicy(Qt::NoFocus);
    noticeLayout_ = new QVBoxLayout(noticeHost_);
    noticeLayout_->setContentsMargins(0, 0, 0, 0);
    noticeLayout_->setSpacing(7);
    noticeHost_->hide();

    character_ = new CharacterWidget(this);
    character_->setMinimumSize(0, 0);
    character_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    layout->addWidget(character_, 0);
}

void PetWindow::updateScaledUiMetrics()
{
    const int margin = scaledPixels(BaseOuterMargin, windowScalePercent_);
    if (layout())
    {
        layout()->setContentsMargins(
            margin,
            margin,
            margin,
            scaledPixels(8, windowScalePercent_));
        layout()->setSpacing(0);
    }

    const QSize baseSize = scaledWindowSize(windowScalePercent_);
    character_->setFixedHeight(std::max(
        1,
        baseSize.height()
            - margin
            - scaledPixels(8, windowScalePercent_)));

    const int noticeScale = std::max(
        MinimumNoticeScalePercent, windowScalePercent_);
    noticeLayout_->setSpacing(scaledPixels(7, noticeScale, 2));
    const int noticeWidth = scaledPixels(BaseNoticeWidth, noticeScale);
    noticeHost_->setFixedWidth(noticeWidth);

    const auto cards = noticeHost_->findChildren<QFrame*>(
        QString(), Qt::FindDirectChildrenOnly);
    for (QFrame* card : cards)
    {
        if (auto* bubble = dynamic_cast<ThoughtBubbleCard*>(card))
        {
            bubble->setVisualScale(windowScalePercent_);
        }
    }

    positionNoticeHost();
}

void PetWindow::positionUsagePanel()
{
    if (!usagePanel_ || !usagePanel_->isVisible()) { usageAnchor_ = QRect(); return; }
    const QScreen* screen = placementScreen(frameGeometry().center());
    // Freeze the local silhouette anchor during each display; breathing must
    // not move the panel. Window moves still translate the fixed local anchor.
    if (usageAnchor_.isEmpty() || usageAnchorSize_ != usagePanel_->size()) {
        usageAnchor_ = character_->visibleBand(usagePanel_->height());
        usageAnchorSize_ = usagePanel_->size();
    }
    const QRect band = usageAnchor_;
    const QRect anchor(character_->mapToGlobal(band.topLeft()), band.size());
    if (screen) usagePanel_->place(anchor,
        noticeHost_->isVisible() ? noticeHost_->frameGeometry() : QRect(), screen->availableGeometry());
}

void PetWindow::positionNoticeHost()
{
    if (!noticeHost_ || !noticeHost_->isVisible())
    {
        return;
    }
    noticeLayout_->activate();
    const int desiredHeight = noticeLayout_->sizeHint().height();
    noticeHost_->setFixedHeight(desiredHeight);

    if (desiredHeight <= 0)
    {
        return;
    }

    const QRect petGeometry = frameGeometry();
    const bool placeOnLeft = noticePlacement_ == QStringLiteral("left");
    QPoint requested(
        petGeometry.left(),
        placeOnLeft
            ? petGeometry.top()
                + scaledPixels(BaseNoticeSideTopOffset, windowScalePercent_)
            : petGeometry.top()
                + scaledPixels(BaseNoticePetOverlap, windowScalePercent_)
                - desiredHeight);
    if (const QScreen* screen = QGuiApplication::screenAt(petGeometry.center()))
    {
        const QRect area = screen->availableGeometry();
        if (placeOnLeft)
        {
            const int sideOverlap = scaledPixels(
                BaseNoticeSideOverlap, windowScalePercent_);
            const int leftSide = petGeometry.left()
                - noticeHost_->width()
                + sideOverlap;
            const int rightSide = petGeometry.right()
                + 1
                - sideOverlap;
            if (leftSide >= area.left())
            {
                requested.setX(leftSide);
            }
            else if (rightSide + noticeHost_->width() - 1 <= area.right())
            {
                requested.setX(rightSide);
            }
        }
        requested.setX(std::clamp(
            requested.x(), area.left(), area.right() - noticeHost_->width() + 1));
        requested.setY(std::clamp(
            requested.y(),
            area.top(),
            std::max(area.top(), area.bottom() - desiredHeight + 1)));
    }
    if (noticeHost_->pos() != requested)
    {
        noticeHost_->move(requested);
    }
    if (!windowDragActive_)
    {
        noticeHost_->raise();
    }
}

void PetWindow::connectInteractions()
{
    connect(character_, &CharacterWidget::clicked, this, [this]() {
        if (!usageEnabled_) return;
        character_->refreshSilhouette();
        usagePanel_->toggle();
        positionUsagePanel();
    });
    connect(&state_, &PetStateController::primaryStateChanged,
            this, [this](const PetStateController::PrimaryState state) {
                switch (state)
                {
                case PetStateController::PrimaryState::Idle:
                    fadeTransientNotices(0);
                    break;
                case PetStateController::PrimaryState::Thinking:
                    fadePersistentNotices(0);
                    addNotice(
                        QStringLiteral("thinking"),
                        QStringLiteral("思考中"),
                        false);
                    break;
                case PetStateController::PrimaryState::Working:
                    fadePersistentNotices(0);
                    addNotice(
                        QStringLiteral("working"),
                        QStringLiteral("工作中"),
                        false);
                    break;
                case PetStateController::PrimaryState::AwaitingApproval:
                    addNotice(
                        QStringLiteral("approval"),
                        QStringLiteral("请求批准"),
                        true);
                    break;
                }
            });
    connect(&state_, &PetStateController::completionPosted,
            this, [this](const QString&) {
                addNotice(
                    QStringLiteral("completed"),
                    QStringLiteral("任务完成"),
                    true);
            });
    connect(&state_, &PetStateController::failurePosted,
            this, [this](const QString&) {
                addNotice(
                    QStringLiteral("failed"),
                    QStringLiteral("任务失败"),
                    true);
            });

    connect(character_, &CharacterWidget::primaryPressed,
            this, &PetWindow::beginWindowDrag);
    connect(character_, &CharacterWidget::primaryDragged,
            this, &PetWindow::continueWindowDrag);
    connect(character_, &CharacterWidget::primaryReleased,
            this, &PetWindow::endWindowDrag);
    connect(character_, &CharacterWidget::contextMenuRequested,
            this, &PetWindow::showContextMenu);

    const QStringList arguments = QCoreApplication::arguments();
    if (!arguments.contains(QStringLiteral("--composite-smoke"))
        && !arguments.contains(QStringLiteral("--live2d-only")))
    {
        auto* bridge = new CodexStatusBridge(this);
        connect(bridge, &CodexStatusBridge::eventReceived,
                this, &PetWindow::handleCodexEvent);
        (void)bridge->start();

        auto* activityWatcher = new CodexActivityWatcher(this);
        connect(activityWatcher, &CodexActivityWatcher::eventDetected,
                this, &PetWindow::handleCodexEvent);
        // Initial discovery can immediately restore an active task. Defer it
        // until construction and the first widget layout are complete.
        QTimer::singleShot(0, activityWatcher, [activityWatcher]() {
            activityWatcher->start();
        });
    }
}

void PetWindow::loadAssets()
{
    const QString base = QCoreApplication::applicationDirPath() + QStringLiteral("/assets/");
    const QHash<QString, QString> files = {
        {QStringLiteral("idle"), QStringLiteral("pose-idle-front-v2.png")},
    };

    for (auto it = files.cbegin(); it != files.cend(); ++it)
    {
        pixmaps_.insert(it.key(), QPixmap(base + it.value()));
    }

    const int fontId = QFontDatabase::addApplicationFont(
        base + QStringLiteral("fonts/站酷快乐体2016修订版.ttf"));
    const QStringList families = QFontDatabase::applicationFontFamilies(fontId);
    if (!families.isEmpty())
    {
        noticeFontFamily_ = families.constFirst();
        usagePanel_->setCuteFont(noticeFontFamily_);
    }
}

void PetWindow::showContextMenu(const QPoint& globalPosition)
{
    RoundedMenu menu;
    QFont menuFont(noticeFontFamily_.isEmpty() ? QStringLiteral("Microsoft YaHei UI") : noticeFontFamily_);
    menuFont.setPixelSize(15);
    menu.setFont(menuFont);
    menu.setStyleSheet(QStringLiteral(
        "QMenu { background:transparent; color:#24345A; border:0; padding:5px; }"
        "QMenu::item { padding:3px 14px 3px 8px; border-radius:5px; margin:1px; }"
        "QMenu::item:selected { background:#E8EEFF; color:#304EDB; }"
        "QMenu::item:disabled { color:#9BA8C2; }"
        "QMenu::separator { height:1px; background:#D8E2F5; margin:4px 8px; }"
        "QLabel { color:#24345A; background:transparent; }"
        "QSlider::groove:horizontal { height:6px; background:#D8E2F5; border-radius:3px; }"
        "QSlider::sub-page:horizontal { background:#4D6BFE; border-radius:3px; }"
        "QSlider::handle:horizontal { width:16px; margin:-5px 0; background:#4D6BFE; border:2px solid white; border-radius:8px; }"));

    auto* scaleMenu = new RoundedMenu(&menu);
    scaleMenu->setTitle(QStringLiteral("调整窗口大小"));
    scaleMenu->setFont(menuFont);
    menu.addMenu(scaleMenu);
    auto* scaleWidget = new QWidget(scaleMenu);
    auto* scaleLayout = new QVBoxLayout(scaleWidget);
    scaleLayout->setContentsMargins(10, 2, 10, 3);
    scaleLayout->setSpacing(0);
    auto* scaleValue = new QLabel(
        QStringLiteral("%1%").arg(windowScalePercent_), scaleWidget);
    scaleValue->setAlignment(Qt::AlignCenter);
    QFont percentFont(QStringLiteral("Segoe UI"));
    percentFont.setPixelSize(17);
    percentFont.setWeight(QFont::DemiBold);
    scaleValue->setFont(percentFont);
    scaleValue->setFixedHeight(22);
    auto* scaleSlider = new QSlider(Qt::Horizontal, scaleWidget);
    const QScreen* scaleScreen = placementScreen(pos());
    const int scaleMaximum = scaleScreen
        ? std::clamp(scaleScreen->availableGeometry().width() * 100 / BaseWindowWidth, 15, 200)
        : 200;
    scaleSlider->setRange(15, scaleMaximum);
    scaleSlider->setSingleStep(1);
    scaleSlider->setPageStep(5);
    scaleSlider->setValue(windowScalePercent_);
    scaleSlider->setMinimumWidth(160);
    scaleSlider->setFixedHeight(20);
    scaleSlider->setToolTip(QStringLiteral("15%–%1%").arg(scaleMaximum));
    scaleLayout->addWidget(scaleValue);
    scaleLayout->addWidget(scaleSlider);
    auto* scaleAction = new QWidgetAction(scaleMenu);
    scaleAction->setDefaultWidget(scaleWidget);
    scaleMenu->addAction(scaleAction);
    connect(scaleSlider, &QSlider::valueChanged, scaleValue,
            [scaleValue](const int value) {
                scaleValue->setText(QStringLiteral("%1%").arg(value));
            });
    auto* scaleFrameTimer = new QTimer(scaleMenu);
    scaleFrameTimer->setSingleShot(true);
    scaleFrameTimer->setTimerType(Qt::PreciseTimer);
    scaleFrameTimer->setInterval(16);
    connect(scaleSlider, &QSlider::valueChanged, scaleFrameTimer,
            [this, scaleFrameTimer]() {
                beginWindowScale();
                if (!scaleFrameTimer->isActive())
                {
                    scaleFrameTimer->start();
                }
            });
    connect(scaleFrameTimer, &QTimer::timeout, this, [this, scaleSlider]() {
        applyWindowScale(scaleSlider->value(), false);
    });
    connect(scaleSlider, &QSlider::sliderReleased, this,
            [this, scaleSlider, scaleFrameTimer]() {
                scaleFrameTimer->stop();
                applyWindowScale(scaleSlider->value(), false);
                endWindowScale();
            });
    connect(scaleMenu, &QMenu::aboutToHide, this,
            [this, scaleSlider, scaleFrameTimer]() {
        scaleFrameTimer->stop();
        applyWindowScale(scaleSlider->value(), false);
        endWindowScale();
        savePreferences();
    });

    auto* placementMenu = new RoundedMenu(&menu);
    placementMenu->setTitle(QStringLiteral("显示位置"));
    placementMenu->setFont(menuFont);
    menu.addMenu(placementMenu);
    QAction* abovePlacement = placementMenu->addAction(QStringLiteral("上方"));
    QAction* leftPlacement = placementMenu->addAction(QStringLiteral("左侧"));
    abovePlacement->setCheckable(true);
    leftPlacement->setCheckable(true);
    abovePlacement->setChecked(noticePlacement_ == QStringLiteral("above"));
    leftPlacement->setChecked(noticePlacement_ == QStringLiteral("left"));

    QAction* lockPetAction = menu.addAction(QStringLiteral("锁定桌宠"));
    lockPetAction->setCheckable(true);
    lockPetAction->setChecked(petLocked_);
    QAction* clearNoticesAction = menu.addAction(QStringLiteral("清除提示"));
    clearNoticesAction->setEnabled(!noticeHost_->findChildren<QFrame*>(
        QString(), Qt::FindDirectChildrenOnly).isEmpty());
    menu.addSeparator();
    QAction* about = menu.addAction(QStringLiteral("关于"));
    QAction* hideAction = tray_ ? menu.addAction(QStringLiteral("隐藏到托盘")) : nullptr;
    QAction* quit = menu.addAction(QStringLiteral("退出"));

    QAction* selected = menu.exec(globalPosition);
    if (!selected)
    {
        return;
    }

    if (selected == abovePlacement || selected == leftPlacement)
    {
        noticePlacement_ = selected == leftPlacement
            ? QStringLiteral("left")
            : QStringLiteral("above");
        positionNoticeHost();
        savePreferences();
    }
    else if (selected == about)
    {
        showAboutDialog();
    }
    else if (selected == lockPetAction)
    {
        petLocked_ = lockPetAction->isChecked();
        windowDragActive_ = false;
        character_->setDragLocked(petLocked_);
        savePreferences();
    }
    else if (selected == clearNoticesAction)
    {
        clearNotices();
    }
    else if (selected == quit)
    {
        exitApplication();
    }
    else if (selected == hideAction)
    {
        hideToTray();
    }
}

void PetWindow::saveMenuForTesting(const QString& path)
{
    QWidget backdrop(nullptr, Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint);
    backdrop.setStyleSheet(QStringLiteral("background: white;"));
    backdrop.setGeometry(320,170,850,600);
    backdrop.show();
    QTimer::singleShot(350, this, [path]() {
        auto* menu = qobject_cast<QMenu*>(QApplication::activePopupWidget());
        if (!menu) return;
        auto capture = [path,menu](QString suffix, QMenu* sub = nullptr) {
            QRect bounds = menu->frameGeometry();
            if (sub) bounds = bounds.united(sub->frameGeometry());
            bounds.adjust(-20,-20,20,20);
            menu->screen()->grabWindow(0,bounds.x(),bounds.y(),bounds.width(),bounds.height()).save(path+suffix+".png");
        };
        capture("-main");
        QList<QMenu*> children;
        for (auto* action : menu->actions()) if (action->menu()) children << action->menu();
        if (children.size()<2) { menu->close(); return; }
        children[0]->popup(menu->pos()+QPoint(menu->width(),0));
        QTimer::singleShot(350,menu,[menu,children,capture]() {
            capture("-size",children[0]);
            children[0]->close();
            children[1]->popup(menu->pos()+QPoint(menu->width(),45));
            QTimer::singleShot(350,menu,[menu,children,capture]() {
                capture("-position",children[1]);
                children[1]->close(); menu->close();
            });
        });
    });
    showContextMenu(QPoint(400, 250));
}

void PetWindow::saveUiForTesting(const QString& prefix)
{
    character_->refreshSilhouette();
#ifdef Q_OS_WIN
    if (qEnvironmentVariableIsSet("WHALEMAID_TEST_SETTINGS_REGISTRY")) {
        const QPoint original = QCursor::pos();
        auto transparentAt = [this](QPoint local) {
            QCursor::setPos(character_->mapToGlobal(local));
            QEventLoop loop;
            QTimer::singleShot(80, &loop, &QEventLoop::quit);
            loop.exec();
            return (GetWindowLongPtr(reinterpret_cast<HWND>(winId()), GWL_EXSTYLE) & WS_EX_TRANSPARENT) != 0;
        };
        const bool outside = transparentAt(QPoint(0,0));
        QPoint inside = character_->rect().center();
        const QRegion region = character_->inputRegion();
        for (int y = character_->height()/4; y < character_->height()/2; ++y) {
            const QPoint candidate(character_->width()/2,y);
            if (region.contains(QRect(candidate-QPoint(8,8),QSize(17,17)))) { inside = candidate; break; }
        }
        const bool insideTransparent = transparentAt(inside);
        QCursor::setPos(original);
        QFile report(prefix + QStringLiteral("-input-check.txt"));
        if (report.open(QIODevice::WriteOnly))
            report.write(QStringLiteral("%1: outside transparent=%2; inside transparent=%3; inside point=%4,%5; accepted=%6\n")
                .arg(outside && !insideTransparent ? "PASS" : "FAIL").arg(outside).arg(insideTransparent).arg(inside.x()).arg(inside.y()).arg(character_->acceptsPointer(inside)).toUtf8());
    }
#endif
    usagePanel_->showPreviewForTesting();
    positionUsagePanel();
    const QPoint quotaPosition = usagePanel_->pos();
    QEventLoop breathingCheck;
    QTimer::singleShot(900, &breathingCheck, &QEventLoop::quit);
    breathingCheck.exec();
    QFile positionReport(prefix + QStringLiteral("-quota-position.txt"));
    if (positionReport.open(QIODevice::WriteOnly))
        positionReport.write(usagePanel_->pos() == quotaPosition ? "PASS: quota position stable during animation\n" : "FAIL: quota position moved\n");
    saveCompositeForTesting(prefix + QStringLiteral("-quota.png"));
    QImage mask(character_->size(), QImage::Format_ARGB32_Premultiplied);
    mask.fill(Qt::transparent);
    QPainter maskPainter(&mask);
    maskPainter.drawPixmap(0, 0, character_->grab());
    maskPainter.setClipRegion(character_->inputRegion());
    maskPainter.fillRect(mask.rect(), QColor(0, 160, 255, 95));
    maskPainter.end();
    mask.save(prefix + QStringLiteral("-hit-area.png"));
    usagePanel_->dismiss(true);
    QTimer::singleShot(250, this, [prefix]() {
        auto* menu = qobject_cast<QMenu*>(QApplication::activePopupWidget());
        if (!menu) return;
        menu->grab().save(prefix + QStringLiteral("-menu.png"));
        int index = 0;
        for (auto* action : menu->actions()) {
            if (auto* sub = action->menu()) {
                sub->popup(menu->pos() + QPoint(menu->width(), 0));
                QApplication::processEvents();
                sub->grab().save(prefix + QStringLiteral("-submenu-%1.png").arg(++index));
                sub->close();
            }
        }
        menu->close();
    });
    showContextMenu(QPoint(400, 250));
    QTimer::singleShot(250, this, [prefix]() {
        if (auto* dialog = QApplication::activeModalWidget()) {
            dialog->grab().save(prefix + QStringLiteral("-about.png"));
            dialog->close();
        }
    });
    showAboutDialog();
}

// Shared by the context menu and the visual packaging checks.
void PetWindow::setWindowScale(const int percent)
{
    applyWindowScale(percent, true);
}

void PetWindow::applyWindowScale(const int percent, const bool persist)
{
    const QPoint anchor = windowScaleActive_ ? windowScaleTopLeftAnchor_ : pos();
    const QScreen* screen = placementScreen(anchor);
    const int maximumPercent = screen
        ? std::clamp(screen->availableGeometry().width() * 100 / BaseWindowWidth, 1, 200)
        : 200;
    const int boundedPercent = std::min(std::clamp(percent, 15, 200), maximumPercent);
    if (boundedPercent == windowScalePercent_)
    {
        return;
    }

    windowScalePercent_ = boundedPercent;
    setFixedSize(scaledWindowSize(windowScalePercent_));
    updateScaledUiMetrics();

    const QPoint requested = clampedTopLeft(anchor);
    if (pos() != requested)
        move(requested);
    if (windowScaleActive_)
        windowScaleTopLeftAnchor_ = requested;
    if (persist)
    {
        savePreferences();
    }
}

void PetWindow::beginWindowScale()
{
    if (windowScaleActive_)
    {
        return;
    }
    windowScaleTopLeftAnchor_ = pos();
    windowScaleActive_ = true;
}

void PetWindow::endWindowScale()
{
    windowScaleActive_ = false;
    if (!screenChangeTimer_ || !screenChangeTimer_->isActive())
        rememberScreenPosition();
}

void PetWindow::showAboutDialog()
{
    QDialog about(this);
    about.setWindowTitle(QStringLiteral("关于 WhaleMaid-for-Codex"));
    about.setModal(true);
    about.setMinimumWidth(380);
    QFont aboutFont(noticeFontFamily_.isEmpty() ? QStringLiteral("Microsoft YaHei UI") : noticeFontFamily_);
    aboutFont.setPixelSize(17);
    about.setFont(aboutFont);
    about.setStyleSheet(QStringLiteral("QDialog { background:#F7F9FF; color:#24345A; } QLabel,QCheckBox { color:#24345A; } QPushButton { background:#E8EEFF; color:#304EDB; padding:5px 18px; border:1px solid #C7D6FA; border-radius:6px; }"));

    auto* layout = new QVBoxLayout(&about);
    auto* information = new QLabel(&about);
    information->setTextFormat(Qt::RichText);
    information->setTextInteractionFlags(Qt::TextBrowserInteraction);
    information->setOpenExternalLinks(true);
    information->setText(QStringLiteral(
        "<p><b>WhaleMaid-for-Codex v1.5.0</b></p>"
        "<p>作者：EussGaler</p>"
        "<p>个人主页：<a href=\"https://eussgaler.github.io/eussgaler-notes/\">"
        "eussgaler.github.io/eussgaler-notes/</a></p>"
        "<p>项目地址：<a href=\"https://github.com/EussGaler/WhaleMaid-for-Codex\">"
        "github.com/EussGaler/WhaleMaid-for-Codex</a></p>"));
    layout->addWidget(information);

    auto* separator = new QFrame(&about);
    separator->setFrameShape(QFrame::HLine);
    separator->setFrameShadow(QFrame::Sunken);
    layout->addWidget(separator);

    auto* startWithWindows = new QCheckBox(
        QStringLiteral("开机时自动启动 WhaleMaid"), &about);
    startWithWindows->setChecked(StartupSettings::isEnabled());
    startWithWindows->setToolTip(QStringLiteral("更改会立即生效，手动启动不会修改此选择"));
    layout->addWidget(startWithWindows);
    auto* enableUsage = new QCheckBox(QStringLiteral("启用额度查询"), &about);
    enableUsage->setChecked(usageEnabled_);
    enableUsage->setObjectName(QStringLiteral("enableUsage"));
    layout->addWidget(enableUsage);
    connect(enableUsage, &QCheckBox::toggled, this, [this](bool enabled) {
        usageEnabled_ = enabled;
        if (!enabled) usagePanel_->dismiss(true);
        savePreferences();
    });

    connect(startWithWindows, &QCheckBox::clicked, &about,
            [&about, startWithWindows](const bool enabled) {
                QString errorMessage;
                if (StartupSettings::setEnabled(enabled, &errorMessage))
                {
                    return;
                }
                const QSignalBlocker blocker(startWithWindows);
                startWithWindows->setChecked(!enabled);
                QMessageBox::warning(
                    &about,
                    QStringLiteral("无法修改开机启动"),
                    errorMessage);
            });

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, &about);
    buttons->button(QDialogButtonBox::Close)->setText(QStringLiteral("关闭"));
    connect(buttons, &QDialogButtonBox::rejected, &about, &QDialog::reject);
    layout->addWidget(buttons);
    about.exec();
}

void PetWindow::showAboutForTesting()
{
    showAboutDialog();
}

bool PetWindow::saveCompositeForTesting(const QString& path)
{
    QRect bounds = frameGeometry();
    if (usagePanel_->isVisible()) bounds = bounds.united(usagePanel_->frameGeometry());
    if (noticeHost_->isVisible())
    {
        bounds = bounds.united(noticeHost_->frameGeometry());
    }

    QImage image(bounds.size(), QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    painter.drawPixmap(frameGeometry().topLeft() - bounds.topLeft(), grab());
    if (noticeHost_->isVisible())
    {
        painter.drawPixmap(
            noticeHost_->frameGeometry().topLeft() - bounds.topLeft(),
            noticeHost_->grab());
    }
    if (usagePanel_->isVisible())
        painter.drawPixmap(usagePanel_->frameGeometry().topLeft() - bounds.topLeft(), usagePanel_->grab());
    painter.end();
    return image.save(path, "PNG");
}

void PetWindow::beginWindowDrag(const QPoint& globalPosition)
{
    usagePanel_->dismiss(true);
    if (petLocked_)
    {
        return;
    }
    // Preserve the exact pointer-to-window offset. Do not snap the window to
    // a guessed anchor when the dragged pose becomes active.
    dragOffset_ = globalPosition - frameGeometry().topLeft();
    windowDragActive_ = true;
}

void PetWindow::continueWindowDrag(const QPoint& globalPosition)
{
    if (!windowDragActive_)
    {
        return;
    }

    const QScreen* screen = placementScreen(globalPosition);
    if (!screen)
        return;
    const QRect area = screen->availableGeometry();
    const int maximumPercent = std::max(1, area.width() * 100 / BaseWindowWidth);
    if (windowScalePercent_ > maximumPercent)
    {
        windowScalePercent_ = maximumPercent;
        setFixedSize(scaledWindowSize(windowScalePercent_));
        updateScaledUiMetrics();
    }
    move(WindowPlacement::clampToVisibleArea(
        WindowPlacement::requestedTopLeft(globalPosition, dragOffset_), size(), area));
}

void PetWindow::endWindowDrag()
{
    if (!windowDragActive_)
    {
        return;
    }

    windowDragActive_ = false;
    savePreferences();
}

// Public entry point used by both the local Codex bridge and UI smoke tests.
void PetWindow::handleCodexEvent(
    const QString& status,
    const QString& message,
    const QString& sessionId,
    const QString& turnId)
{
    if (status == QStringLiteral("activate"))
    {
        restoreFromTray();
        show();
        setWindowState(windowState() & ~Qt::WindowMinimized);
        raise();
        activateWindow();
        if (noticeHost_->isVisible())
        {
            positionNoticeHost();
            noticeHost_->raise();
        }
        return;
    }

    if (status == QStringLiteral("shutdown"))
    {
        QApplication::quit();
        return;
    }

    const QString effectiveSession = sessionId.isEmpty()
        ? QStringLiteral("manual")
        : sessionId;

    if (status == QStringLiteral("idle"))
    {
        sessionStates_.remove(effectiveSession);
        if (latestSessionId_ == effectiveSession)
        {
            applyLatestSessionState();
        }
        return;
    }

    const auto existing = sessionStates_.constFind(effectiveSession);
    if (existing != sessionStates_.constEnd()
        && existing->status == status
        && existing->turnId == turnId)
    {
        return;
    }

    SessionState snapshot;
    snapshot.status = status;
    snapshot.message = message;
    snapshot.turnId = turnId;
    snapshot.sequence = ++sessionSequence_;
    sessionStates_.insert(effectiveSession, snapshot);
    latestSessionId_ = effectiveSession;

    applyLatestSessionState();
}

void PetWindow::applyLatestSessionState()
{
    if (sessionStates_.isEmpty())
    {
        latestSessionId_.clear();
        state_.setPrimaryState(PetStateController::PrimaryState::Idle);
        return;
    }

    auto latest = sessionStates_.constBegin();
    for (auto it = sessionStates_.constBegin(); it != sessionStates_.constEnd(); ++it)
    {
        if (it.value().sequence > latest.value().sequence)
        {
            latest = it;
        }
    }
    latestSessionId_ = latest.key();
    const SessionState& snapshot = latest.value();
    if (snapshot.status == QStringLiteral("thinking"))
    {
        state_.setPrimaryState(PetStateController::PrimaryState::Thinking);
    }
    else if (snapshot.status == QStringLiteral("working"))
    {
        state_.setPrimaryState(PetStateController::PrimaryState::Working);
    }
    else if (snapshot.status == QStringLiteral("approval"))
    {
        state_.setPrimaryState(PetStateController::PrimaryState::AwaitingApproval);
    }
    else if (snapshot.status == QStringLiteral("completed"))
    {
        const QString outcomeKey = latest.key()
            + QChar(0x1f)
            + (snapshot.turnId.isEmpty()
                   ? QStringLiteral("no-turn:") + snapshot.message
                   : snapshot.turnId);
        if (!postedOutcomeKeys_.contains(outcomeKey))
        {
            postedOutcomeKeys_.insert(outcomeKey);
            state_.postCompletion(snapshot.message);
        }
        state_.setPrimaryState(PetStateController::PrimaryState::Idle);
    }
    else if (snapshot.status == QStringLiteral("failed"))
    {
        const QString outcomeKey = latest.key()
            + QChar(0x1f)
            + (snapshot.turnId.isEmpty()
                   ? QStringLiteral("no-turn:") + snapshot.message
                   : snapshot.turnId);
        if (!postedOutcomeKeys_.contains(outcomeKey))
        {
            postedOutcomeKeys_.insert(outcomeKey);
            state_.postFailure(snapshot.message);
        }
        state_.setPrimaryState(PetStateController::PrimaryState::Idle);
    }
    else if (snapshot.status == QStringLiteral("clear"))
    {
        clearNotices();
    }
}

void PetWindow::closeEvent(QCloseEvent* event)
{
    if (tray_ && !exiting_)
    {
        event->ignore();
        hideToTray();
        return;
    }
    usagePanel_->hide();
    savePreferences();
    noticeHost_->hide();
    const QString flagPath = PlatformPaths::manualExitFlagPath();
    if (!flagPath.isEmpty())
    {
        const QString directory = QFileInfo(flagPath).absolutePath();
        QDir().mkpath(directory);
        QFile flag(flagPath);
        if (flag.open(QIODevice::WriteOnly | QIODevice::Truncate))
        {
            flag.write("User closed WhaleMaid.\n");
        }
    }
    event->accept();
    QApplication::quit();
}

void PetWindow::setupTray()
{
    const auto args = QCoreApplication::arguments();
    if (tray_ || args.contains(QStringLiteral("--live2d-only"))
        || args.contains(QStringLiteral("--composite-smoke"))
        || !QSystemTrayIcon::isSystemTrayAvailable()) return;
    tray_ = new QSystemTrayIcon(this);
    tray_->setIcon(QIcon(QStringLiteral(":/icons/tray.png")));
    tray_->setToolTip(QStringLiteral("WhaleMaid-for-Codex v1.5.0"));
    auto* menu = new QMenu(this);
    connect(menu->addAction(QStringLiteral("显示桌宠")), &QAction::triggered, this, &PetWindow::restoreFromTray);
    connect(menu->addAction(QStringLiteral("隐藏到托盘")), &QAction::triggered, this, &PetWindow::hideToTray);
    menu->addSeparator();
    connect(menu->addAction(QStringLiteral("关于")), &QAction::triggered, this, &PetWindow::showAboutDialog);
    connect(menu->addAction(QStringLiteral("退出")), &QAction::triggered, this, &PetWindow::exitApplication);
    tray_->setContextMenu(menu);
    connect(tray_, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason reason) {
        if (reason == QSystemTrayIcon::DoubleClick) restoreFromTray();
    });
    tray_->show();
}

void PetWindow::hideToTray()
{
    savePreferences();
    hiddenToTray_ = true;
    usagePanel_->hide();
    clearNotices();
    character_->setRenderingPaused(true);
    hide();
}

void PetWindow::restoreFromTray()
{
    hiddenToTray_ = false;
    character_->setRenderingPaused(false);
    showNormal();
    raise();
    clearNotices();
    const auto snapshot = sessionStates_.value(latestSessionId_);
    if (snapshot.status == QStringLiteral("thinking"))
        addNotice(QStringLiteral("thinking"), QStringLiteral("思考中"), false);
    else if (snapshot.status == QStringLiteral("working"))
        addNotice(QStringLiteral("working"), QStringLiteral("工作中"), false);
    else if (snapshot.status == QStringLiteral("approval"))
        addNotice(QStringLiteral("approval"), QStringLiteral("请求批准"), true);
}

void PetWindow::exitApplication()
{
    exiting_ = true;
    if (tray_) tray_->hide();
    close();
}

void PetWindow::restorePreferences()
{
    const PetPreferencesData preferences = PetPreferences::load();
    windowScalePercent_ = preferences.scalePercent;
    setFixedSize(scaledWindowSize(windowScalePercent_));
    updateScaledUiMetrics();

    petLocked_ = preferences.locked;
    usageEnabled_ = preferences.usageEnabled;
    noticePlacement_ = preferences.noticePlacement;
    windowDragActive_ = false;
    character_->setDragLocked(petLocked_);

    QPoint requested;
    bool restoredPosition = false;
    if (preferences.hasPosition)
    {
        const auto screens = QGuiApplication::screens();
        QScreen* targetScreen = QGuiApplication::primaryScreen();
        for (QScreen* screen : screens)
            if (screen->name() == preferences.screenName)
                targetScreen = screen;
        if (preferences.hasRelativePosition && targetScreen)
        {
            requested = WindowPlacement::positionFromRelative(
                preferences.relativePosition, targetScreen->availableGeometry());
            restoredPosition = true;
        }
        if (!restoredPosition && !preferences.screenName.isEmpty() && preferences.hasScreenOffset)
        {
            for (const QScreen* screen : screens)
            {
                if (screen->name() == preferences.screenName)
                {
                    requested = screen->availableGeometry().topLeft()
                        + preferences.screenOffset;
                    restoredPosition = true;
                    break;
                }
            }
        }

        if (!restoredPosition)
        {
            const QRect savedWindow(preferences.topLeft, size());
            for (const QScreen* screen : screens)
            {
                if (savedWindow.intersects(screen->availableGeometry()))
                {
                    requested = preferences.topLeft;
                    restoredPosition = true;
                    break;
                }
            }
        }
    }

    if (!restoredPosition)
    {
        if (const QScreen* screen = QGuiApplication::primaryScreen())
        {
            const QRect area = screen->availableGeometry();
            requested = QPoint(
                area.right() - width() - 20,
                area.bottom() - height() - 20);
        }
    }

    if (const QScreen* screen = placementScreen(requested))
    {
        const int maximumPercent = std::max(1, screen->availableGeometry().width() * 100 / BaseWindowWidth);
        windowScalePercent_ = std::min(windowScalePercent_, maximumPercent);
        setFixedSize(scaledWindowSize(windowScalePercent_));
        updateScaledUiMetrics();
    }
    move(clampedTopLeft(requested));
}

void PetWindow::savePreferences()
{
    if (!screenChangeTimer_ || !screenChangeTimer_->isActive())
        rememberScreenPosition();
    PetPreferencesData preferences;
    preferences.scalePercent = windowScalePercent_;
    preferences.locked = petLocked_;
    preferences.usageEnabled = usageEnabled_;
    preferences.noticePlacement = noticePlacement_;
    preferences.hasPosition = true;
    preferences.topLeft = frameGeometry().topLeft();

    if (const QScreen* screen = placementScreen(pos()))
    {
        preferences.screenName = screen->name();
        preferences.hasScreenOffset = true;
        preferences.screenOffset = preferences.topLeft
            - screen->availableGeometry().topLeft();
    }
    preferences.screenName = positionScreenName_;
    preferences.hasRelativePosition = !positionScreenName_.isEmpty();
    preferences.relativePosition = relativePosition_;

    PetPreferences::save(preferences);
}

void PetWindow::rememberScreenPosition()
{
    if (const QScreen* screen = placementScreen(pos()))
    {
        positionScreenName_ = screen->name();
        relativePosition_ = WindowPlacement::relativePosition(pos(), screen->availableGeometry());
    }
}

void PetWindow::watchScreen(QScreen* screen)
{
    connect(screen, &QScreen::availableGeometryChanged, this, [this]() {
        screenChangeTimer_->start();
    });
    connect(screen, &QScreen::geometryChanged, this, [this]() {
        screenChangeTimer_->start();
    });
    connect(screen, &QScreen::logicalDotsPerInchChanged, this, [this]() {
        screenChangeTimer_->start();
    });
}

void PetWindow::restoreScreenPosition()
{
    if (windowDragActive_ || windowScaleActive_)
    {
        screenChangeTimer_->start();
        return;
    }
    QScreen* target = QGuiApplication::primaryScreen();
    for (QScreen* screen : QGuiApplication::screens())
        if (screen->name() == positionScreenName_)
            target = screen;
    if (!target)
        return;
    restoringScreenPosition_ = true;
    const QRect area = target->availableGeometry();
    const int maximumPercent = std::max(1, area.width() * 100 / BaseWindowWidth);
    windowScalePercent_ = std::min(windowScalePercent_, maximumPercent);
    setFixedSize(scaledWindowSize(windowScalePercent_));
    updateScaledUiMetrics();
    move(WindowPlacement::clampToVisibleArea(
        WindowPlacement::positionFromRelative(relativePosition_, area), size(), area));
    restoringScreenPosition_ = false;
    savePreferences();
}

QScreen* PetWindow::placementScreen(const QPoint& position) const
{
    if (QScreen* screen = QGuiApplication::screenAt(position))
        return screen;
    QScreen* nearest = nullptr;
    qint64 nearestDistance = std::numeric_limits<qint64>::max();
    for (QScreen* screen : QGuiApplication::screens())
    {
        const QRect area = screen->availableGeometry();
        const qint64 distanceX = qint64(position.x()) - std::clamp(position.x(), area.left(), area.right());
        const qint64 distanceY = qint64(position.y()) - std::clamp(position.y(), area.top(), area.bottom());
        const qint64 distance = distanceX * distanceX + distanceY * distanceY;
        if (distance < nearestDistance)
        {
            nearestDistance = distance;
            nearest = screen;
        }
    }
    return nearest;
}

void PetWindow::moveEvent(QMoveEvent* event)
{
    QWidget::moveEvent(event);
    positionNoticeHost();
}

void PetWindow::addNotice(
    const QString& kind, const QString& title, const bool persistent)
{
    if (hiddenToTray_) return;
    fadeTransientNotices(0);

    auto* card = new ThoughtBubbleCard(
        kind, title, noticeFontFamily_, persistent, noticeHost_);
    card->setVisualScale(windowScalePercent_);

    if (QToolButton* close = card->closeButton())
    {
        connect(close, &QToolButton::clicked, this, [this, card]() {
            removeNotice(card);
        });
    }

    noticeLayout_->addWidget(card);
    noticeHost_->show();
    positionNoticeHost();
    QTimer::singleShot(0, this, [this]() { positionNoticeHost(); });
}

void PetWindow::fadeTransientNotices(const int delayMilliseconds)
{
    const auto cards = noticeHost_->findChildren<QFrame*>(
        QString(), Qt::FindDirectChildrenOnly);
    for (QFrame* card : cards)
    {
        if (!card->property("persistent").toBool()
            && !card->property("fading").toBool())
        {
            fadeAndRemoveNotice(card, delayMilliseconds);
        }
    }
}

void PetWindow::fadePersistentNotices(const int delayMilliseconds)
{
    const auto cards = noticeHost_->findChildren<QFrame*>(
        QString(), Qt::FindDirectChildrenOnly);
    for (QFrame* card : cards)
    {
        if (card->property("persistent").toBool()
            && !card->property("fading").toBool())
        {
            fadeAndRemoveNotice(card, delayMilliseconds);
        }
    }
}

void PetWindow::fadeAndRemoveNotice(QFrame* card, const int delayMilliseconds)
{
    if (!card)
    {
        return;
    }
    card->setProperty("fading", true);
    QPointer<QFrame> guarded(card);
    QTimer::singleShot(delayMilliseconds, this, [this, guarded]() {
        if (!guarded)
        {
            return;
        }
        auto* effect = new QGraphicsOpacityEffect(guarded);
        guarded->setGraphicsEffect(effect);
        auto* animation = new QPropertyAnimation(effect, "opacity", guarded);
        animation->setDuration(450);
        animation->setStartValue(1.0);
        animation->setEndValue(0.0);
        connect(animation, &QPropertyAnimation::finished, this, [this, guarded]() {
            if (guarded)
            {
                removeNotice(guarded);
            }
        });
        animation->start(QAbstractAnimation::DeleteWhenStopped);
    });
}

void PetWindow::removeNotice(QFrame* card)
{
    if (!card)
    {
        return;
    }
    card->hide();
    noticeLayout_->removeWidget(card);
    card->deleteLater();
    noticeLayout_->invalidate();
    noticeHost_->updateGeometry();
    if (layout())
    {
        layout()->activate();
    }
    update();
    QTimer::singleShot(0, this, [this]() {
        if (noticeHost_->findChildren<QFrame*>(
                QString(), Qt::FindDirectChildrenOnly).isEmpty())
        {
            noticeHost_->hide();
        }
        positionNoticeHost();
    });
}

void PetWindow::clearNotices()
{
    const auto cards = noticeHost_->findChildren<QFrame*>(
        QString(), Qt::FindDirectChildrenOnly);
    for (QFrame* card : cards)
    {
        noticeLayout_->removeWidget(card);
        card->hide();
        card->deleteLater();
    }
    noticeHost_->hide();
    positionNoticeHost();
}

QPoint PetWindow::clampedTopLeft(const QPoint& requested) const
{
    const QScreen* screen = placementScreen(requested);
    if (!screen)
        return requested;

    return WindowPlacement::clampToVisibleArea(
        requested,
        size(),
        screen->availableGeometry());
}

void PetWindow::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Escape)
    {
        close();
        return;
    }
    QWidget::keyPressEvent(event);
}
