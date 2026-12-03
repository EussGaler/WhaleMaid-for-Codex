#pragma once

#include "PetStateController.hpp"

#include <QHash>
#include <QPoint>
#include <QPixmap>
#include <QPointer>
#include <QSet>
#include <QString>
#include <QWidget>

class CharacterWidget;
class UsagePanel;
class QCloseEvent;
class QFrame;
class QLabel;
class QMoveEvent;
class QScreen;
class QTimer;
class QSystemTrayIcon;
class QVBoxLayout;

class PetWindow final : public QWidget
{
    Q_OBJECT

public:
    explicit PetWindow(QWidget* parent = nullptr);
    ~PetWindow() override;
    void handleCodexEvent(
        const QString& status,
        const QString& message,
        const QString& sessionId = {},
        const QString& turnId = {});
    void setWindowScale(int percent);
    void showAboutForTesting();
    void saveMenuForTesting(const QString& path);
    void saveUiForTesting(const QString& prefix);
    bool saveCompositeForTesting(const QString& path);
    void restoreFromTray();
    void exitApplication();

protected:
    void closeEvent(QCloseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void moveEvent(QMoveEvent* event) override;

private:
    friend class PetWindowGeometryTests;
    void buildUi();
    void setupTray();
    void hideToTray();
    QSystemTrayIcon* tray_ = nullptr;
    bool hiddenToTray_ = false;
    bool exiting_ = false;
    void connectInteractions();
    void loadAssets();
    void restorePreferences();
    void savePreferences();
    void watchScreen(QScreen* screen);
    void restoreScreenPosition();
    QScreen* placementScreen(const QPoint& position) const;
    void rememberScreenPosition();
    void showContextMenu(const QPoint& globalPosition);
    void applyWindowScale(int percent, bool persist);
    void beginWindowScale();
    void endWindowScale();
    void updateScaledUiMetrics();
    void positionNoticeHost();
    void showAboutDialog();
    void beginWindowDrag(const QPoint& globalPosition);
    void continueWindowDrag(const QPoint& globalPosition);
    void endWindowDrag();
    void addNotice(const QString& kind, const QString& title, bool persistent);
    void fadeTransientNotices(int delayMilliseconds);
    void fadePersistentNotices(int delayMilliseconds);
    void fadeAndRemoveNotice(QFrame* card, int delayMilliseconds);
    void removeNotice(QFrame* card);
    void clearNotices();
    void applyLatestSessionState();

    struct SessionState
    {
        QString status;
        QString message;
        QString turnId;
        qint64 sequence = 0;
    };

    [[nodiscard]] QPoint clampedTopLeft(const QPoint& requested) const;
    PetStateController state_;
    CharacterWidget* character_ = nullptr;
    UsagePanel* usagePanel_ = nullptr;
    void positionUsagePanel();
    QWidget* noticeHost_ = nullptr;
    QVBoxLayout* noticeLayout_ = nullptr;

    QPoint dragOffset_;
    bool windowDragActive_ = false;
    QPoint windowScaleTopLeftAnchor_;
    bool windowScaleActive_ = false;
    QTimer* screenChangeTimer_ = nullptr;
    QString positionScreenName_;
    QPointF relativePosition_;
    bool restoringScreenPosition_ = false;
    bool petLocked_ = false;
    bool usageEnabled_ = true;
    QRect usageAnchor_;
    QSize usageAnchorSize_;
    QString noticePlacement_ = QStringLiteral("above");
    int windowScalePercent_ = 75;
    QHash<QString, QPixmap> pixmaps_;
    QHash<QString, SessionState> sessionStates_;
    QSet<QString> postedOutcomeKeys_;
    QString latestSessionId_;
    qint64 sessionSequence_ = 0;
    QString noticeFontFamily_;
};
