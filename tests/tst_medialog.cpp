#include "MediaLog.h"

#include <QTest>

#include <dlfcn.h>

using namespace jot;

class TestMediaLog : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void quietsFFmpegUnlessAsked();
};

void TestMediaLog::quietsFFmpegUnlessAsked()
{
    quietMediaLog(false);
    using GetLevel = int (*)();
    const auto level = reinterpret_cast<GetLevel>(dlsym(RTLD_DEFAULT, "av_log_get_level"));
    if (!level)
        QSKIP("Qt's media backend here is not FFmpeg");
    // Fatal errors only, as normal; FFmpeg's own default when debugging.
    QCOMPARE(level(), 8);
    quietMediaLog(true);
    QCOMPARE(level(), 32);
}

QTEST_MAIN(TestMediaLog)
#include "tst_medialog.moc"
