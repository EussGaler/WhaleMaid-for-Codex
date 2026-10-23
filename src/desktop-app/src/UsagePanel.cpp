#include "UsagePanel.hpp"
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QLabel>
#include <QPainter>
#include <QStandardPaths>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>
#ifdef Q_OS_WIN
#define NOMINMAX
#include <windows.h>
#endif

QString UsagePanel::executable()
{
    const QString configured = qEnvironmentVariable("CODEX_CLI_PATH");
    if (QFileInfo(configured).isFile()) return configured;
#ifdef Q_OS_WIN
    const QString local = qEnvironmentVariable("LOCALAPPDATA");
    QDir bins(local + QStringLiteral("/OpenAI/Codex/bin"));
    for (const auto& entry : bins.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Time))
    {
        const QString path = entry.absoluteFilePath() + QStringLiteral("/codex.exe");
        if (QFileInfo(path).isFile()) return path;
    }
    QDir apps(qEnvironmentVariable("ProgramFiles") + QStringLiteral("/WindowsApps"));
    for (const auto& entry : apps.entryInfoList({QStringLiteral("OpenAI.Codex_*")}, QDir::Dirs, QDir::Time))
        for (const QString& suffix : {QStringLiteral("/app/resources/codex.exe"), QStringLiteral("/app/bin/codex.exe")})
            if (QFileInfo(entry.absoluteFilePath() + suffix).isFile()) return entry.absoluteFilePath() + suffix;
#endif
    // VS Code extension binaries need not be on PATH.
    for (const QString& folder : {QStringLiteral("/.vscode/extensions"), QStringLiteral("/.vscode-insiders/extensions")})
    {
        QDir extensions(QDir::homePath() + folder);
        for (const auto& entry : extensions.entryInfoList({QStringLiteral("openai.chatgpt-*")}, QDir::Dirs, QDir::Time))
        {
#ifdef Q_OS_WIN
            const QString suffix = QStringLiteral("/bin/windows-x86_64/codex.exe");
#else
            const QString suffix = QStringLiteral("/bin/linux-x86_64/codex");
#endif
            if (QFileInfo(entry.absoluteFilePath() + suffix).isFile()) return entry.absoluteFilePath() + suffix;
        }
    }
    return QStandardPaths::findExecutable(QStringLiteral("codex"));
}

QList<UsagePanel::Row> UsagePanel::parseLimits(const QJsonObject& result)
{
    QJsonObject buckets = result.value(QStringLiteral("rateLimitsByLimitId")).toObject();
    if (buckets.isEmpty() && result.value(QStringLiteral("rateLimits")).isObject())
        buckets.insert(QStringLiteral("codex"), result.value(QStringLiteral("rateLimits")));
    QList<Row> rows;
    for (auto bucket = buckets.begin(); bucket != buckets.end(); ++bucket)
    {
        const auto object = bucket.value().toObject();
        for (const QString& key : {QStringLiteral("primary"), QStringLiteral("secondary")})
        {
            const auto window = object.value(key).toObject();
            const auto used = window.value(QStringLiteral("usedPercent"));
            const double minutes = window.value(QStringLiteral("windowDurationMins")).toDouble();
            if (!used.isDouble() || !std::isfinite(used.toDouble()) || minutes <= 0) continue;
            const double remaining = std::clamp(100.0 - used.toDouble(), 0.0, 100.0);
            const QString duration = minutes == 10080 ? QStringLiteral("每周")
                : minutes >= 1440 && std::fmod(minutes, 1440) == 0 ? QStringLiteral("%1天").arg(minutes / 1440)
                : minutes >= 60 && std::fmod(minutes, 60) == 0 ? QStringLiteral("%1小时").arg(minutes / 60)
                : QStringLiteral("%1分钟").arg(minutes);
            const auto reset = window.value(QStringLiteral("resetsAt"));
            const QString resetText = reset.isDouble() && reset.toDouble() > 0
                ? QDateTime::fromSecsSinceEpoch(static_cast<qint64>(reset.toDouble())).toLocalTime().toString(QStringLiteral("MM-dd HH:mm"))
                : QStringLiteral("时间未知");
            QString label = object.value(QStringLiteral("limitName")).toString(bucket.key());
            if (buckets.size() == 1 && bucket.key() == QStringLiteral("codex")) label.clear();
            rows.append({(label.isEmpty() ? QString() : label + QStringLiteral(" · ")) + duration,
                         resetText, remaining});
        }
    }
    return rows;
}

QString UsagePanel::formatLimits(const QJsonObject& result)
{
    QStringList text;
    for (const Row& row : parseLimits(result))
        text << row.label.toHtmlEscaped() + QStringLiteral(" 剩余 <b>%1%</b>").arg(row.remaining, 0, 'f', 0);
    return text.join(QStringLiteral("<br>"));
}

UsagePanel::UsagePanel(QWidget* parent)
    : QFrame(parent, Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint), text_(new QLabel(this))
{
    setAttribute(Qt::WA_ShowWithoutActivating);
    setAttribute(Qt::WA_TranslucentBackground);
    setFocusPolicy(Qt::NoFocus);
    setObjectName(QStringLiteral("usagePanel"));
    setStyleSheet(QStringLiteral("QFrame#usagePanel { background:#F7F9FF; border:1px solid #B8C9F9; border-radius:12px; } QLabel { color:#24345A; border:0; background:transparent; font-size:14px; }"));
    text_->setTextFormat(Qt::RichText);
    text_->hide(); // Accessible test/status text; visual layout is drawn with fixed metrics.
    setFixedSize(236, 110);
    fade_.setTargetObject(this);
    fade_.setPropertyName("windowOpacity");
    fade_.setDuration(450);
    fade_.setEasingCurve(QEasingCurve::InOutQuad);
    connect(&fade_, &QPropertyAnimation::finished, this, [this]() {
        if (fadingOut_) { hide(); fadingOut_ = false; }
    });
    dismiss_.setSingleShot(true);
    deadline_.setSingleShot(true);
    connect(&dismiss_, &QTimer::timeout, this, [this]() { dismiss(); });
    connect(&deadline_, &QTimer::timeout, this, [this]() { finish(QStringLiteral("查询超时，请稍后重试")); });
#ifdef Q_OS_WIN
    process_.setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments* args) {
        args->flags |= CREATE_NO_WINDOW;
    });
#endif
    connect(&process_, &QProcess::started, this, [this]() {
        send(1, QStringLiteral("initialize"), {{QStringLiteral("clientInfo"), QJsonObject{
            {QStringLiteral("name"), QStringLiteral("whalemaid_usage")},
            {QStringLiteral("version"), QStringLiteral("1.4.0")}}}});
    });
    connect(&process_, &QProcess::readyReadStandardError, this, [this]() { process_.readAllStandardError(); });
    connect(&process_, &QProcess::errorOccurred, this, [this]() {
        if (expectedId_) finish(QStringLiteral("无法启动 Codex 额度服务"));
    });
    connect(&process_, &QProcess::finished, this, [this](int, QProcess::ExitStatus) {
        if (expectedId_) finish(QStringLiteral("额度服务已退出，请检查 Codex 登录状态"));
    });
    connect(&process_, &QProcess::readyReadStandardOutput, this, [this]() {
        buffer_ += process_.readAllStandardOutput();
        if (buffer_.size() > 2 * 1024 * 1024) { finish(QStringLiteral("额度服务返回异常")); return; }
        while (buffer_.contains('\n'))
        {
            const auto end = buffer_.indexOf('\n');
            const auto message = QJsonDocument::fromJson(buffer_.left(end)).object();
            buffer_.remove(0, end + 1);
            if (!expectedId_ || message.value(QStringLiteral("id")).toInt(-1) != expectedId_) continue;
            if (message.contains(QStringLiteral("error"))) { finish(QStringLiteral("无法读取额度，请检查 Codex 登录与网络")); return; }
            const auto result = message.value(QStringLiteral("result")).toObject();
            if (expectedId_ == 1)
            {
                process_.write("{\"method\":\"initialized\"}\n");
                send(2, QStringLiteral("account/read"), {{QStringLiteral("refreshToken"), false}});
            }
            else if (expectedId_ == 2)
            {
                const auto account = result.value(QStringLiteral("account")).toObject();
                if (account.isEmpty()) { finish(QStringLiteral("请先在 Codex 登录账号")); return; }
                if (account.value(QStringLiteral("type")).toString() == QStringLiteral("apiKey"))
                { finish(QStringLiteral("API Key 登录不提供订阅额度")); return; }
                send(3, QStringLiteral("account/rateLimits/read"));
            }
            else
            {
                const QString formatted = formatLimits(result);
                rows_ = parseLimits(result);
                if (!formatted.isEmpty()) { cache_ = formatted; cachedRows_ = rows_; cachedAt_ = QDateTime::currentMSecsSinceEpoch(); }
                finish(formatted.isEmpty() ? QStringLiteral("当前账号未返回额度窗口") : formatted);
                return;
            }
        }
    });
}

UsagePanel::~UsagePanel()
{
    process_.disconnect(this);
    if (process_.state() != QProcess::NotRunning) { process_.kill(); process_.waitForFinished(1500); }
}

void UsagePanel::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(QColor(QStringLiteral("#B8C9F9")), 1));
    painter.setBrush(QColor(QStringLiteral("#F7F9FF")));
    painter.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 12, 12);
    QFont title(family_); title.setPixelSize(19);
    painter.setFont(title);
    painter.setPen(QColor(QStringLiteral("#294991")));
    painter.drawText(QRect(16, 12, width()-32, 26), Qt::AlignVCenter, QStringLiteral("Codex 剩余额度"));
    painter.setPen(QColor(QStringLiteral("#DFE8FF")));
    painter.drawLine(16, 43, width()-16, 43);
    if (rows_.isEmpty())
    {
        QFont body(family_); body.setPixelSize(16); painter.setFont(body);
        painter.setPen(QColor(QStringLiteral("#63789F")));
        QString message = text_->text();
        message.remove(QStringLiteral("<b>Codex 剩余额度</b><br><br>"));
        painter.drawText(QRect(16, 52, width()-32, height()-64), Qt::TextWordWrap | Qt::AlignVCenter, message);
        return;
    }
    for (int i=0; i<rows_.size(); ++i)
    {
        const Row& row = rows_.at(i);
        const int y = 52 + i*65;
        QFont label(family_); label.setPixelSize(17); painter.setFont(label);
        painter.setPen(QColor(QStringLiteral("#385581")));
        const QString clipped = painter.fontMetrics().elidedText(row.label, Qt::ElideRight, width()-100);
        painter.drawText(QRect(16,y,width()-100,22), Qt::AlignVCenter, clipped);
        QFont number(QStringLiteral("Segoe UI")); number.setPixelSize(21); number.setWeight(QFont::DemiBold); painter.setFont(number);
        painter.setPen(QColor(QStringLiteral("#4D6BFE")));
        painter.drawText(QRect(width()-82,y,66,22), Qt::AlignRight|Qt::AlignVCenter, QStringLiteral("%1%").arg(row.remaining,0,'f',0));
        const QRectF track(16,y+27,width()-32,6);
        painter.setPen(Qt::NoPen); painter.setBrush(QColor(QStringLiteral("#E3EBFF")));
        painter.drawRoundedRect(track,3,3);
        if (row.remaining > 0) { painter.setBrush(QColor(QStringLiteral("#6D8BFF")));
            painter.drawRoundedRect(QRectF(track.x(),track.y(),track.width()*row.remaining/100,6),3,3); }
        QFont resetFont(QStringLiteral("Microsoft YaHei UI")); resetFont.setPixelSize(12); painter.setFont(resetFont);
        painter.setPen(QColor(QStringLiteral("#788CAD")));
        painter.drawText(QRect(16,y+37,width()-32,18), Qt::AlignVCenter, row.reset + QStringLiteral(" 重置"));
    }
}

void UsagePanel::send(int id, const QString& method, const QJsonObject& params)
{
    expectedId_ = id;
    process_.write(QJsonDocument(QJsonObject{{QStringLiteral("id"), id},
        {QStringLiteral("method"), method}, {QStringLiteral("params"), params}}).toJson(QJsonDocument::Compact) + '\n');
}

void UsagePanel::finish(const QString& text)
{
    expectedId_ = 0;
    deadline_.stop();
    process_.kill();
    text_->setText(QStringLiteral("<b>Codex 剩余额度</b><br><br>") + text);
    setFixedHeight(rows_.isEmpty() ? 112 : 52 + rows_.size()*65 + 6);
    update();
    if (isVisible()) dismiss_.start(3000);
}

void UsagePanel::toggle()
{
    if (isVisible() && !fadingOut_) { dismiss(); return; }
    fade_.stop(); fadingOut_ = false;
    setWindowOpacity(0);
    show();
    raise();
    fade_.setStartValue(0.0); fade_.setEndValue(1.0); fade_.start();
    if (!cache_.isEmpty() && QDateTime::currentMSecsSinceEpoch() - cachedAt_ < 30000)
    { rows_ = cachedRows_; finish(cache_); return; }
    if (process_.state() != QProcess::NotRunning)
    {
        if (!expectedId_) dismiss_.start(3000);
        return;
    }
    rows_.clear();
    text_->setText(QStringLiteral("<b>Codex 剩余额度</b><br><br>正在读取…"));
    setFixedHeight(112); update();
    const QString path = executable();
    if (path.isEmpty()) { finish(QStringLiteral("未找到 Codex，请安装桌面端或 VS Code 扩展")); return; }
    buffer_.clear();
    expectedId_ = 1;
    deadline_.start(12000);
    process_.start(path, {QStringLiteral("app-server"), QStringLiteral("--stdio")});
}

void UsagePanel::place(const QRect& pet, const QRect& notices, const QRect& screen)
{
    if (!isVisible()) return;
    const QList<QPoint> choices = {QPoint(pet.right() + 8, pet.top()),
        QPoint(pet.left() - width() - 8, pet.top()), QPoint(pet.center().x()-width()/2, pet.top() - height() - 8)};
    for (QPoint point : choices)
    {
        point.setX(std::clamp(point.x(), screen.left(), std::max(screen.left(), screen.right() - width() + 1)));
        point.setY(std::clamp(point.y(), screen.top(), std::max(screen.top(), screen.bottom() - height() + 1)));
        const QRect candidate(point, size());
        if (!candidate.intersects(pet) && (!notices.isValid() || !candidate.intersects(notices)))
        { move(point); return; }
    }
    // Do not cover approvals/the face when a very large pet fills the display.
    hide();
}

void UsagePanel::dismiss(bool immediately)
{
    dismiss_.stop(); fade_.stop();
    if (immediately) { expectedId_=0; deadline_.stop(); process_.kill(); hide(); fadingOut_=false; return; }
    fadingOut_=true; fade_.setStartValue(windowOpacity()); fade_.setEndValue(0.0); fade_.start();
}

void UsagePanel::showPreviewForTesting()
{
    rows_ = {{QStringLiteral("5小时"), QStringLiteral("10-17 21:56"), 37},
             {QStringLiteral("每周"), QStringLiteral("10-22 14:13"), 64}};
    finish(QStringLiteral("示例数据"));
    setWindowOpacity(1); show();
}
