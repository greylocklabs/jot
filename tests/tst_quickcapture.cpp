#include "QuickCapture.h"

#include <QDBusObjectPath>
#include <QSignalSpy>
#include <QTest>

using namespace Qt::StringLiterals;

class TestQuickCapture : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void isNotThereWithoutThePortal();
    void passesOnTheDesktopsToken();
    void tellsWhichCommandsKeyWasPressed();
};

void TestQuickCapture::isNotThereWithoutThePortal()
{
    // A bus with no portal on it, as on an older desktop or with no session at all.
    jot::QuickCapture capture(QDBusConnection(u"jot-test-no-bus"_s));
    QSignalSpy changed(&capture, &jot::QuickCapture::changed);
    QVERIFY(!capture.available());
    capture.setWanted(true);
    QVERIFY(!capture.bound());
    QVERIFY(capture.trigger().isEmpty());
    capture.setWanted(false);
    QVERIFY(changed.isEmpty());
}

void TestQuickCapture::passesOnTheDesktopsToken()
{
    // The key pressed, with the token that lets the window come to the front over another.
    jot::QuickCapture capture(QDBusConnection(u"jot-test-no-bus"_s));
    QSignalSpy activated(&capture, &jot::QuickCapture::activated);
    const QVariantMap options{{u"activation_token"_s, u"kwin-42"_s}};
    QVERIFY(QMetaObject::invokeMethod(
        &capture, "shortcutActivated", Q_ARG(QDBusObjectPath, QDBusObjectPath()),
        Q_ARG(QString, u"quick-add"_s), Q_ARG(qulonglong, 0), Q_ARG(QVariantMap, options)));
    QCOMPARE(activated.count(), 1);
    QCOMPARE(activated.first().first().toString(), u"kwin-42"_s);
}

void TestQuickCapture::tellsWhichCommandsKeyWasPressed()
{
    jot::QuickCapture capture(QDBusConnection(u"jot-test-no-bus"_s));
    // Without the portal, asking for keys does nothing.
    capture.setCommands({{u"dailyNote"_s, u"Today's note"_s}});
    QVERIFY(!capture.bound());
    QSignalSpy command(&capture, &jot::QuickCapture::commandActivated);
    QSignalSpy quickAdd(&capture, &jot::QuickCapture::activated);
    const QVariantMap options{{u"activation_token"_s, u"kwin-7"_s}};
    QVERIFY(QMetaObject::invokeMethod(
        &capture, "shortcutActivated", Q_ARG(QDBusObjectPath, QDBusObjectPath()),
        Q_ARG(QString, u"dailyNote"_s), Q_ARG(qulonglong, 0), Q_ARG(QVariantMap, options)));
    QCOMPARE(command.count(), 1);
    QCOMPARE(command.first().at(0).toString(), u"dailyNote"_s);
    QCOMPARE(command.first().at(1).toString(), u"kwin-7"_s);
    QVERIFY(quickAdd.isEmpty());
}

QTEST_GUILESS_MAIN(TestQuickCapture)
#include "tst_quickcapture.moc"
