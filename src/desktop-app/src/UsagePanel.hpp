#pragma once
#include <QFrame>
#include <QProcess>
#include <QTimer>
#include <QJsonObject>
#include <QPropertyAnimation>

class QLabel;
class QVBoxLayout;

// Independent tool window: never resize the Live2D surface to show quota.
class UsagePanel final : public QFrame
{
    Q_OBJECT
public:
    explicit UsagePanel(QWidget* parent = nullptr);
    ~UsagePanel() override;
    void toggle();
    void dismiss(bool immediately = false);
    void setCuteFont(const QString& family) { family_ = family; update(); }
    void showPreviewForTesting();
    void place(const QRect& pet, const QRect& notices, const QRect& screen);
    static QString executable();
    static QString formatLimits(const QJsonObject& result);
protected:
    void paintEvent(QPaintEvent*) override;
private:
    struct Row { QString label; QString reset; double remaining; };
    static QList<Row> parseLimits(const QJsonObject& result);
    QList<Row> rows_;
    QList<Row> cachedRows_;
    QString family_ = QStringLiteral("Microsoft YaHei UI");
    QPropertyAnimation fade_;
    bool fadingOut_ = false;
    void send(int id, const QString& method, const QJsonObject& params = {});
    void finish(const QString& text);
    QLabel* text_;
    QProcess process_;
    QTimer deadline_;
    QTimer dismiss_;
    QByteArray buffer_;
    QString cache_;
    qint64 cachedAt_ = 0;
    int expectedId_ = 0;
};
