#pragma once

#include <QPixmap>
#include <QOpenGLWidget>
#include <QString>
#include <QTimer>
#include <QRegion>

#include <memory>

class QEnterEvent;
class QMouseEvent;

class Live2DScene;

class CharacterWidget final : public QOpenGLWidget
{
    Q_OBJECT

public:
    explicit CharacterWidget(QWidget* parent = nullptr);
    ~CharacterWidget() override;

    void setCharacterPixmap(const QPixmap& pixmap);
    void setDragLocked(bool locked);
    void setRenderingPaused(bool paused);
    void refreshSilhouette();
    bool acceptsPointer(const QPoint& local) const;
    bool pointerHeld() const { return primaryDown_; }
    QRect visibleBand(int logicalHeight) const;
    QRegion inputRegion() const { return inputRegion_; }
    static QRegion insetSilhouette(const QImage& image);

Q_SIGNALS:
    void pointerEntered();
    void pointerLeft();
    void pointerMoved(const QPointF& localPosition);
    void primaryPressed(const QPoint& globalPosition);
    void primaryDragged(const QPoint& globalPosition);
    void primaryReleased();
    void clicked();
    void contextMenuRequested(const QPoint& globalPosition);

protected:
    void initializeGL() override;
    void paintGL() override;
    void resizeGL(int width, int height) override;
    void enterEvent(QEnterEvent* event) override;
    void leaveEvent(QEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;

private:
    void cleanupGL();
    bool graphicsFailed_ = false;
    bool renderingPaused_ = false;
    QPixmap pixmap_;
#if defined(WHALE_HAS_LIVE2D)
    std::unique_ptr<Live2DScene> live2D_;
#endif
    QTimer animationTimer_;
    QTimer dragReleaseTimer_;
    bool primaryDown_ = false;
    bool dragLocked_ = false;
    bool dragged_ = false;
    QPoint pressPosition_;
    QTimer silhouetteTimer_;
    QImage silhouette_;
    QRegion inputRegion_;
    QRect visibleBounds_;
};
