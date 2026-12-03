#if defined(WHALE_HAS_LIVE2D)
#include <GL/glew.h>
#endif

#include "CharacterWidget.hpp"

#if defined(WHALE_HAS_LIVE2D)
#include "live2d/Live2DScene.hpp"
#endif

#include <QCoreApplication>
#include <QApplication>
#include <QCursor>
#include <QEnterEvent>
#include <QGuiApplication>
#include <QMouseEvent>
#include <QPainter>
#include <QOpenGLContext>
#include <QDebug>

#include <algorithm>
#include <cmath>

namespace
{
int physicalPixels(const int logicalPixels, const qreal devicePixelRatio)
{
    return std::max(1, static_cast<int>(std::lround(logicalPixels * devicePixelRatio)));
}
}

CharacterWidget::CharacterWidget(QWidget* parent)
    : QOpenGLWidget(parent)
{
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_AlwaysStackOnTop);
    setMouseTracking(true);
    setCursor(Qt::OpenHandCursor);
    setUpdateBehavior(QOpenGLWidget::NoPartialUpdate);

    animationTimer_.setTimerType(Qt::PreciseTimer);
    animationTimer_.setInterval(16);
    connect(&animationTimer_, &QTimer::timeout, this, [this]() { update(); });
    animationTimer_.start();
    silhouetteTimer_.setInterval(250);
    connect(&silhouetteTimer_, &QTimer::timeout, this, &CharacterWidget::refreshSilhouette);
    silhouetteTimer_.start();

    dragReleaseTimer_.setTimerType(Qt::PreciseTimer);
    dragReleaseTimer_.setInterval(16);
    connect(&dragReleaseTimer_, &QTimer::timeout, this, [this]() {
        if (primaryDown_ && !(QGuiApplication::mouseButtons() & Qt::LeftButton))
        {
            primaryDown_ = false;
            dragReleaseTimer_.stop();
            setCursor(dragLocked_ ? Qt::ArrowCursor : Qt::OpenHandCursor);
            Q_EMIT primaryReleased();
        }
    });
}

CharacterWidget::~CharacterWidget()
{
    if (context())
        disconnect(context(), nullptr, this, nullptr);
    cleanupGL();
}

void CharacterWidget::cleanupGL()
{
    silhouetteTimer_.stop();
    animationTimer_.stop();
    if (context())
        disconnect(context(), &QOpenGLContext::aboutToBeDestroyed,
                   this, &CharacterWidget::cleanupGL);
#if defined(WHALE_HAS_LIVE2D)
    if (context())
    {
        makeCurrent();
        live2D_.reset();
        doneCurrent();
    }
#endif
}

void CharacterWidget::setCharacterPixmap(const QPixmap& pixmap)
{
    pixmap_ = pixmap;
    update();
}

void CharacterWidget::setDragLocked(const bool locked)
{
    dragLocked_ = locked;
    primaryDown_ = false;
    dragReleaseTimer_.stop();
    setCursor(dragLocked_ ? Qt::ArrowCursor : Qt::OpenHandCursor);
}

void CharacterWidget::setRenderingPaused(const bool paused)
{
    renderingPaused_ = paused;
    if (paused)
    {
        animationTimer_.stop();
        silhouetteTimer_.stop();
    }
    else if (!graphicsFailed_)
    {
        animationTimer_.start();
        silhouetteTimer_.start();
        update();
    }
}

void CharacterWidget::initializeGL()
{
    graphicsFailed_ = false;
    if (!renderingPaused_)
    {
        animationTimer_.start();
        silhouetteTimer_.start();
    }
#if defined(WHALE_HAS_LIVE2D)
    // Release resources while their owning context is still current, then
    // initializeGL will recreate them when Qt supplies a replacement context.
    connect(context(), &QOpenGLContext::aboutToBeDestroyed,
            this, &CharacterWidget::cleanupGL, Qt::DirectConnection);
    glewExperimental = GL_TRUE;
    if (glewInit() == GLEW_OK)
    {
        // GLEW may leave GL_INVALID_ENUM behind on a compatibility context.
        // A lost context can keep reporting errors; never spin indefinitely.
        const GLenum initializationError = glGetError();
        if (initializationError != GL_NO_ERROR && initializationError != GL_INVALID_ENUM)
        {
            graphicsFailed_ = true;
            animationTimer_.stop();
            silhouetteTimer_.stop();
            qCritical() << "OpenGL initialization failed:" << Qt::hex << initializationError;
            return;
        }

        live2D_ = std::make_unique<Live2DScene>();
        const qreal ratio = devicePixelRatioF();
        if (!live2D_->initialize(
                QCoreApplication::applicationDirPath()
                    + QStringLiteral("/Resources/WhaleMaid"),
                QStringLiteral("WhaleMaid-runtime-v1"),
                physicalPixels(width(), ratio),
                physicalPixels(height(), ratio)))
        {
            live2D_.reset();
        }
    }
#endif
}

void CharacterWidget::paintGL()
{
    if (graphicsFailed_)
        return;
#if defined(WHALE_HAS_LIVE2D)
    if (live2D_)
    {
        const QPoint cursor = mapFromGlobal(QCursor::pos());
        const float horizontalRange = std::max(1.0F, static_cast<float>(width()) * 0.9F);
        const float verticalRange = std::max(1.0F, static_cast<float>(height()) * 0.75F);
        const float eyeCenterX = static_cast<float>(width()) * 0.5F;
        const float eyeCenterY = static_cast<float>(height()) * 0.28F;
        const float pointerX = std::clamp(
            (static_cast<float>(cursor.x()) - eyeCenterX) / horizontalRange,
            -1.0F,
            1.0F);
        const float pointerY = std::clamp(
            (eyeCenterY - static_cast<float>(cursor.y())) / verticalRange,
            -1.0F,
            1.0F);
        live2D_->setPointer(pointerX, pointerY);

        const qreal ratio = devicePixelRatioF();
        live2D_->render(
            physicalPixels(width(), ratio),
            physicalPixels(height(), ratio));
        const GLenum renderError = glGetError();
        if (renderError == GL_OUT_OF_MEMORY || renderError == GL_CONTEXT_LOST)
        {
            // Do not keep allocating/readback/rendering after the driver reports
            // resource exhaustion. A newly created context resets this state.
            graphicsFailed_ = true;
            animationTimer_.stop();
            silhouetteTimer_.stop();
            qCritical() << "OpenGL rendering suspended:" << Qt::hex << renderError;
        }
        return;
    }
#endif

    glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    if (pixmap_.isNull())
    {
        return;
    }

    QPainter painter(this);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);

    const QSize fitted = pixmap_.size().scaled(size(), Qt::KeepAspectRatio);
    const QRect target(
        (width() - fitted.width()) / 2,
        height() - fitted.height(),
        fitted.width(),
        fitted.height());
    painter.drawPixmap(target, pixmap_);
}

void CharacterWidget::resizeGL(const int width, const int height)
{
#if defined(WHALE_HAS_LIVE2D)
    if (live2D_ && !graphicsFailed_)
    {
        const qreal ratio = devicePixelRatioF();
        live2D_->resize(
            physicalPixels(width, ratio),
            physicalPixels(height, ratio));
    }
#else
    Q_UNUSED(width)
    Q_UNUSED(height)
#endif
}

void CharacterWidget::enterEvent(QEnterEvent* event)
{
    Q_EMIT pointerEntered();
    QWidget::enterEvent(event);
}

void CharacterWidget::leaveEvent(QEvent* event)
{
    Q_EMIT pointerLeft();
    QWidget::leaveEvent(event);
}

void CharacterWidget::mouseMoveEvent(QMouseEvent* event)
{
    Q_EMIT pointerMoved(event->position());
    if (primaryDown_ && !dragged_
        && (event->globalPosition().toPoint() - pressPosition_).manhattanLength()
            >= QApplication::startDragDistance())
    {
        dragged_ = true;
        if (!dragLocked_)
        {
            setCursor(Qt::ClosedHandCursor);
            Q_EMIT primaryPressed(pressPosition_);
        }
    }
    if (primaryDown_ && dragged_ && !dragLocked_)
    {
        Q_EMIT primaryDragged(event->globalPosition().toPoint());
    }
    QWidget::mouseMoveEvent(event);
}

void CharacterWidget::mousePressEvent(QMouseEvent* event)
{
    if (!acceptsPointer(event->position().toPoint())) { event->ignore(); return; }
    if (event->button() == Qt::LeftButton)
    {
        primaryDown_ = true;
        dragged_ = false;
        pressPosition_ = event->globalPosition().toPoint();
        dragReleaseTimer_.start();
        event->accept();
        return;
    }

    if (event->button() == Qt::RightButton)
    {
        Q_EMIT contextMenuRequested(event->globalPosition().toPoint());
        event->accept();
        return;
    }

    QWidget::mousePressEvent(event);
}

QRegion CharacterWidget::insetSilhouette(const QImage& source)
{
    QRegion region;
    const QImage image = source.convertToFormat(QImage::Format_ARGB32);
    for (int y = 0; y < image.height(); ++y)
    {
        const auto* pixels = reinterpret_cast<const QRgb*>(image.constScanLine(y));
        int start = -1;
        for (int x = 0; x <= image.width(); ++x)
        {
            const bool opaque = x < image.width() && qAlpha(pixels[x]) >= 160;
            if (opaque && start < 0) start = x;
            if (!opaque && start >= 0) { region += QRect(start, y, x - start, 1); start = -1; }
        }
    }
    // Erode two logical pixels on every side, without clipping the rendered model.
    const QRegion original = region;
    for (int dx : {-2, 0, 2}) for (int dy : {-2, 0, 2})
        region &= original.translated(dx, dy);
    return region;
}

void CharacterWidget::refreshSilhouette()
{
    if (!isVisible() || !isValid() || primaryDown_ || graphicsFailed_) return;
    const QImage frame = grabFramebuffer();
    if (frame.isNull()) return;
    const QImage candidate = frame.scaled(size(), Qt::IgnoreAspectRatio, Qt::FastTransformation)
                      .convertToFormat(QImage::Format_ARGB32);
    // Preserve the last usable hit region if a CPU-side allocation fails.
    if (candidate.isNull()) return;
    silhouette_ = candidate;
    inputRegion_ = insetSilhouette(silhouette_);
    visibleBounds_ = inputRegion_.boundingRect();
}

bool CharacterWidget::acceptsPointer(const QPoint& local) const
{
    return silhouette_.isNull() ? rect().contains(local) : inputRegion_.contains(local);
}

QRect CharacterWidget::visibleBand(int logicalHeight) const
{
    if (visibleBounds_.isEmpty()) return rect();
    // Use the silhouette in the panel's vertical band, not the wide transparent canvas.
    int left = silhouette_.width(), right = -1;
    const int top = std::max(0, visibleBounds_.top() - 2);
    const int bottom = std::min(silhouette_.height() - 1, top + logicalHeight);
    for (int y = top; y <= bottom; ++y)
    {
        const auto* pixels = reinterpret_cast<const QRgb*>(silhouette_.constScanLine(y));
        for (int x = 0; x < silhouette_.width(); ++x)
            if (qAlpha(pixels[x]) > 16) { left = std::min(left, x); right = std::max(right, x); }
    }
    return right < left ? visibleBounds_ : QRect(left, top, right-left+1, logicalHeight);
}

void CharacterWidget::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton && primaryDown_)
    {
        primaryDown_ = false;
        dragReleaseTimer_.stop();
        setCursor(dragLocked_ ? Qt::ArrowCursor : Qt::OpenHandCursor);
        Q_EMIT primaryReleased();
        if (!dragged_ && (event->globalPosition().toPoint() - pressPosition_).manhattanLength()
            < QApplication::startDragDistance())
            Q_EMIT clicked();
        event->accept();
        return;
    }

    QWidget::mouseReleaseEvent(event);
}
