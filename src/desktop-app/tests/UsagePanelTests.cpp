#include "UsagePanel.hpp"
#include "CharacterWidget.hpp"
#include <QLabel>
#include <QJsonDocument>
#include <QSignalSpy>
#include <QtTest>

class UsagePanelTests : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void silhouetteInset()
    {
        QImage image(40,40,QImage::Format_ARGB32);
        image.fill(Qt::transparent);
        for (int y=5;y<35;++y) for(int x=5;x<35;++x) image.setPixelColor(x,y,Qt::white);
        const auto region = CharacterWidget::insetSilhouette(image);
        QVERIFY(!region.contains(QPoint(5,20)));
        QVERIFY(region.contains(QPoint(8,20)));
        QVERIFY(!region.contains(QPoint(0,0)));
    }
    void animatedDismiss()
    {
        UsagePanel panel;
        panel.showPreviewForTesting();
        panel.dismiss();
        QVERIFY(panel.isVisible());
        QTRY_VERIFY_WITH_TIMEOUT(!panel.isVisible(),1000);
    }
    void actualWindows()
    {
        const auto input = QJsonDocument::fromJson(R"({"rateLimitsByLimitId":{"codex":{"primary":{"usedPercent":25,"windowDurationMins":43200},"secondary":null}}})").object();
        const auto text = UsagePanel::formatLimits(input);
        QVERIFY(text.contains(QStringLiteral("30天")));
        QVERIFY(text.contains(QStringLiteral("75%")));
        QVERIFY(!text.contains(QStringLiteral("每周")));
        QVERIFY(UsagePanel::formatLimits({}).isEmpty());
    }
    void invalidAndMultipleBuckets()
    {
        const auto input = QJsonDocument::fromJson(R"({"rateLimitsByLimitId":{"a":{"primary":{"usedPercent":0,"windowDurationMins":300}},"b":{"primary":{"usedPercent":100,"windowDurationMins":10080}},"c":{"primary":{"windowDurationMins":300}}}})").object();
        const auto text = UsagePanel::formatLimits(input);
        QVERIFY(text.contains(QStringLiteral("100%")));
        QVERIFY(text.contains(QStringLiteral("0%")));
        QVERIFY(text.contains(QStringLiteral("每周")));
    }
    void clickVersusDrag()
    {
        CharacterWidget widget;
        QSignalSpy clicks(&widget, &CharacterWidget::clicked);
        QSignalSpy drags(&widget, &CharacterWidget::primaryPressed);
        QTest::mouseClick(&widget, Qt::LeftButton, Qt::NoModifier, QPoint(30,30));
        QCOMPARE(clicks.count(), 1);
        QCOMPARE(drags.count(), 0);
        QTest::mousePress(&widget, Qt::LeftButton, Qt::NoModifier, QPoint(30,30));
        QTest::mouseMove(&widget, QPoint(80,80));
        QTest::mouseRelease(&widget, Qt::LeftButton, Qt::NoModifier, QPoint(80,80));
        QCOMPARE(clicks.count(), 1);
        QCOMPARE(drags.count(), 1);
        widget.setDragLocked(true);
        QTest::mouseClick(&widget, Qt::LeftButton, Qt::NoModifier, QPoint(30,30));
        QCOMPARE(clicks.count(), 2);
    }
    void optionalRealQuotaRead()
    {
        if (!qEnvironmentVariableIsSet("WHALEMAID_TEST_REAL_QUOTA"))
            QSKIP("Real account read is opt-in");
        QVERIFY(!UsagePanel::executable().isEmpty());
        UsagePanel panel;
        panel.toggle();
        auto* label = panel.findChild<QLabel*>();
        QVERIFY(label);
        QTRY_VERIFY_WITH_TIMEOUT(!label->text().contains(QStringLiteral("正在读取")), 15000);
        qInfo().noquote() << "Quota read result:" << label->text();
        QVERIFY(label->text().contains(QStringLiteral("剩余 <b>")));
        const QString imagePath = qEnvironmentVariable("WHALEMAID_TEST_QUOTA_IMAGE");
        if (!imagePath.isEmpty()) QVERIFY(panel.grab().save(imagePath));
        panel.toggle();
        QTRY_VERIFY_WITH_TIMEOUT(!panel.isVisible(),1000);
        panel.toggle();
        QVERIFY(panel.isVisible());
        QTRY_VERIFY_WITH_TIMEOUT(!panel.isVisible(), 4000);
    }
};
QTEST_MAIN(UsagePanelTests)
#include "UsagePanelTests.moc"
