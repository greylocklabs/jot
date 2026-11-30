#include "jot/ImageSize.h"

#include <QTest>

using namespace jot;
using namespace Qt::StringLiterals;

class TestImageSize : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void readsTheSizeAfterABar_data();
    void readsTheSizeAfterABar();
    void fitsThePictureToItsRoom();
    void writesAWidth();
};

void TestImageSize::readsTheSizeAfterABar_data()
{
    QTest::addColumn<QString>("alt");
    QTest::addColumn<QString>("words");
    QTest::addColumn<int>("width");
    QTest::addColumn<int>("height");
    QTest::addColumn<int>("percent");
    QTest::newRow("width") << u"ferry|300"_s << u"ferry"_s << 300 << 0 << 0;
    QTest::newRow("both") << u"ferry | 300x200"_s << u"ferry"_s << 300 << 200 << 0;
    QTest::newRow("share") << u"ferry|30%"_s << u"ferry"_s << 0 << 0 << 30;
    QTest::newRow("only a size") << u"|120"_s << QString() << 120 << 0 << 0;
    QTest::newRow("none") << u"ferry"_s << u"ferry"_s << 0 << 0 << 0;
    QTest::newRow("words after") << u"a|b"_s << u"a|b"_s << 0 << 0 << 0;
    QTest::newRow("zero") << u"ferry|0"_s << u"ferry|0"_s << 0 << 0 << 0;
}

void TestImageSize::readsTheSizeAfterABar()
{
    QFETCH(QString, alt);
    const ImageSize size = readImageSize(alt);
    QTEST(size.alt, "words");
    QTEST(size.width, "width");
    QTEST(size.height, "height");
    QTEST(size.percent, "percent");
}

void TestImageSize::fitsThePictureToItsRoom()
{
    const QSize natural(480, 220);
    // Without a size, natural, made to fit.
    QCOMPARE(shownImageSize(natural, {}, 800, 600), natural);
    QCOMPARE(shownImageSize(natural, {}, 240, 600), QSize(240, 110));
    QCOMPARE(shownImageSize(natural, {}, 800, 110), QSize(240, 110));
    // A width keeps the shape, and may be larger than the picture.
    QCOMPARE(shownImageSize(natural, readImageSize(u"|960"_s), 1000, 100), QSize(960, 440));
    // Both are kept, narrowed to the room in that shape.
    QCOMPARE(shownImageSize(natural, readImageSize(u"|300x300"_s), 800, 100), QSize(300, 300));
    QCOMPARE(shownImageSize(natural, readImageSize(u"|300x300"_s), 150, 100), QSize(150, 150));
    // A share of the room.
    QCOMPARE(shownImageSize(natural, readImageSize(u"|50%"_s), 800, 100), QSize(400, 183));
}

void TestImageSize::writesAWidth()
{
    QCOMPARE(withImageWidth(u"ferry"_s, 300), u"ferry|300"_s);
    QCOMPARE(withImageWidth(u"ferry|30%"_s, 300), u"ferry|300"_s);
    QCOMPARE(withImageWidth(QString(), 120), u"|120"_s);
}

QTEST_GUILESS_MAIN(TestImageSize)
#include "tst_imagesize.moc"
