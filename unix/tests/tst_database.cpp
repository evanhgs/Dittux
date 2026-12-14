#include "core/ClipFormats.h"
#include "core/Crc32.h"
#include "core/Database.h"

#include <QBuffer>
#include <QImage>
#include <QTemporaryDir>
#include <QtTest>

namespace {
QList<ClipFormat> textClip(const QString &text)
{
    return {{ClipFormats::UnicodeText, ClipFormats::encodeUnicodeText(text)}};
}

QByteArray pngBytes(const QImage &img)
{
    QByteArray out;
    QBuffer buf(&out);
    buf.open(QIODevice::WriteOnly);
    img.save(&buf, "PNG");
    return out;
}
} // namespace

class TstDatabase : public QObject
{
    Q_OBJECT

private slots:
    void init()
    {
        m_dir = std::make_unique<QTemporaryDir>();
        QVERIFY(m_dir->isValid());
        QVERIFY2(m_db.open(m_dir->filePath(QStringLiteral("Ditto.db"))), qPrintable(m_db.lastError()));
    }
    void cleanup()
    {
        m_db.close();
        m_dir.reset();
    }

    void crc32CheckValue()
    {
        QCOMPARE(Crc32::of("123456789"), 0xCBF43926u);
        Crc32 c; // cumulative == one-shot
        c.update("12345");
        c.update("6789");
        QCOMPARE(c.value(), 0xCBF43926u);
    }

    void schemaCreated()
    {
        QCOMPARE(m_db.scalar(QStringLiteral("SELECT COUNT(*) FROM sqlite_master WHERE type='table' "
                                            "AND name IN ('Main','Data','Types','CopyBuffers','MainDeletes')")), 5);
        QCOMPARE(m_db.scalar(QStringLiteral("SELECT COUNT(*) FROM sqlite_master WHERE type='trigger' "
                                            "AND name IN ('delete_data_trigger','MainDeletes_delete_data_trigger')")), 2);
        QCOMPARE(m_db.scalar(QStringLiteral(
                     "SELECT COUNT(*) FROM sqlite_master WHERE type='index' AND name IN ("
                     "'Main_ID','Data_ID','Main_ClipOrder','Main_ClipGroupOrder','Main_ParentId','Main_IsGroup',"
                     "'Data_ParentId_Format','Main_TopLevelParentID','Main_TopLevel','Main_InGroup2',"
                     "'Main_ShortCut2','Main_MoveToGroup','Main_CRC')")), 13);
    }

    void reopenKeepsData()
    {
        QVERIFY(m_db.insertClip(textClip(QStringLiteral("persist"))) > 0);
        m_db.close();
        QVERIFY(m_db.open(m_dir->filePath(QStringLiteral("Ditto.db"))));
        QCOMPARE(m_db.clipCount(), 1);
    }

    void insertTextRoundTrip()
    {
        const QString text = QStringLiteral("héllo 🎉");
        const qint64 id = m_db.insertClip(textClip(text));
        QVERIFY(id > 0);
        QCOMPARE(m_db.clipCount(), 1);

        const QList<ClipFormat> back = m_db.loadFormats(id);
        QCOMPARE(back.size(), 1);
        QCOMPARE(back.first().name, ClipFormats::UnicodeText);
        QCOMPARE(ClipFormats::textOf(back), text);
        QVERIFY(back.first().data.endsWith(QByteArray(2, '\0'))); // null terminator

        const QList<ClipRow> rows = m_db.list(QString(), 10, 0);
        QCOMPARE(rows.size(), 1);
        QCOMPARE(rows.first().text, text);
        QVERIFY(!rows.first().hasImage);

        // Defaults mirrored from Clip.cpp.
        QCOMPARE(m_db.scalar(QStringLiteral("SELECT lParentID FROM Main")), -1);
        QCOMPARE(m_db.scalar(QStringLiteral("SELECT clipOrder FROM Main")), 0);
        QCOMPARE(m_db.scalar(QStringLiteral("SELECT stickyClipOrder FROM Main")), -2147483647);
    }

    void duplicateMovesToTop()
    {
        const qint64 a = m_db.insertClip(textClip(QStringLiteral("alpha")));
        const qint64 b = m_db.insertClip(textClip(QStringLiteral("beta")));
        QVERIFY(a > 0 && b > 0 && a != b);
        const qint64 orderBefore = m_db.scalar(QStringLiteral("SELECT clipOrder FROM Main WHERE lID=%1").arg(a));

        QCOMPARE(m_db.insertClip(textClip(QStringLiteral("alpha"))), a);
        QCOMPARE(m_db.clipCount(), 2);
        QVERIFY(m_db.scalar(QStringLiteral("SELECT clipOrder FROM Main WHERE lID=%1").arg(a)) > orderBefore);
        QCOMPARE(m_db.list(QString(), 10, 0).first().id, a);
    }

    void crcStoredSigned()
    {
        const QList<ClipFormat> clip = textClip(QStringLiteral("crc"));
        Crc32 c;
        c.update(clip.first().data);
        m_db.insertClip(clip);
        QCOMPARE(m_db.scalar(QStringLiteral("SELECT CRC FROM Main")), static_cast<qint64>(static_cast<qint32>(c.value())));
    }

    void pngRoundTrip()
    {
        QImage img(8, 6, QImage::Format_ARGB32);
        img.fill(Qt::red);
        const QByteArray png = pngBytes(img);
        const qint64 id = m_db.insertClip({{ClipFormats::Png, png}});
        QVERIFY(id > 0);

        const QList<ClipFormat> back = m_db.loadFormats(id);
        QCOMPARE(back.size(), 1);
        QCOMPARE(back.first().data, png);
        const QImage loaded = ClipFormats::imageOf(back);
        QCOMPARE(loaded.size(), img.size());
        QCOMPARE(loaded.pixel(2, 2), img.pixel(2, 2));

        const QList<ClipRow> rows = m_db.list(QString(), 10, 0);
        QCOMPARE(rows.first().text, QStringLiteral("PNG"));
        QVERIFY(rows.first().hasImage);
    }

    void dibIsDisplayable()
    {
        // 2x2 24-bit BITMAPINFO without file header (as stored by Windows Ditto).
        QByteArray dib;
        auto le32 = [&](quint32 v) { dib.append(reinterpret_cast<const char *>(&v), 4); };
        auto le16 = [&](quint16 v) { dib.append(reinterpret_cast<const char *>(&v), 2); };
        le32(40); le32(2); le32(2); le16(1); le16(24); le32(0); le32(16); le32(0); le32(0); le32(0); le32(0);
        for (int i = 0; i < 2; ++i) { // rows padded to 8 bytes; BGR
            for (int x = 0; x < 2; ++x) { dib.append(char(0)); dib.append(char(0)); dib.append(char(0xFF)); }
            dib.append(2, '\0');
        }
        const QImage img = ClipFormats::imageFromDib(dib);
        QVERIFY(!img.isNull());
        QCOMPARE(img.size(), QSize(2, 2));
        QCOMPARE(QColor(img.pixel(0, 0)), QColor(Qt::red));

        const qint64 id = m_db.insertClip({{ClipFormats::Dib, dib}});
        QVERIFY(m_db.list(QString(), 10, 0).first().hasImage);
        QVERIFY(!ClipFormats::imageOf(m_db.loadFormats(id)).isNull());
    }

    void deleteLeavesNoData()
    {
        const qint64 a = m_db.insertClip(textClip(QStringLiteral("one")));
        m_db.insertClip(textClip(QStringLiteral("two")));
        QCOMPARE(m_db.scalar(QStringLiteral("SELECT COUNT(*) FROM Data")), 2);

        QVERIFY(m_db.deleteClip(a));
        QCOMPARE(m_db.clipCount(), 1);
        QCOMPARE(m_db.scalar(QStringLiteral("SELECT COUNT(*) FROM Data")), 1);
        QCOMPARE(m_db.scalar(QStringLiteral("SELECT COUNT(*) FROM Data WHERE lParentID=%1").arg(a)), 0);
        QCOMPARE(m_db.scalar(QStringLiteral("SELECT COUNT(*) FROM MainDeletes")), 0);
        QVERIFY(m_db.loadFormats(a).isEmpty());
    }

    void deleteAllEmptiesHistory()
    {
        for (int i = 0; i < 5; ++i)
            m_db.insertClip(textClip(QStringLiteral("clip %1").arg(i)));
        const qint64 sticky = m_db.insertClip(textClip(QStringLiteral("protected")));
        QVERIFY(m_db.exec(QStringLiteral("UPDATE Main SET lDontAutoDelete=1 WHERE lID=%1").arg(sticky)));

        QCOMPARE(m_db.deleteAll(), 6);
        QCOMPARE(m_db.clipCount(), 0);
        QCOMPARE(m_db.scalar(QStringLiteral("SELECT COUNT(*) FROM Data")), 0);
        QCOMPARE(m_db.scalar(QStringLiteral("SELECT COUNT(*) FROM MainDeletes")), 0);
        QVERIFY(m_db.list(QString(), 10, 0).isEmpty());

        // The database stays usable afterwards.
        QVERIFY(m_db.insertClip(textClip(QStringLiteral("after"))) > 0);
        QCOMPARE(m_db.clipCount(), 1);
        QCOMPARE(m_db.deleteAll(), 1);
        QCOMPARE(m_db.deleteAll(), 0);
    }

    void pruneToLimit()
    {
        for (int i = 0; i < 10; ++i)
            QVERIFY(m_db.insertClip(textClip(QStringLiteral("clip %1").arg(i)), 4) > 0);
        QCOMPARE(m_db.clipCount(), 4);
        QCOMPARE(m_db.scalar(QStringLiteral("SELECT COUNT(*) FROM Data")), 4);
        const QList<ClipRow> rows = m_db.list(QString(), 10, 0);
        QCOMPARE(rows.first().text, QStringLiteral("clip 9")); // newest kept
        QCOMPARE(rows.last().text, QStringLiteral("clip 6"));
    }

    void pruneSkipsProtectedClips()
    {
        const qint64 keep = m_db.insertClip(textClip(QStringLiteral("keep")));
        QVERIFY(m_db.exec(QStringLiteral("UPDATE Main SET lDontAutoDelete=1 WHERE lID=%1").arg(keep)));
        for (int i = 0; i < 5; ++i)
            m_db.insertClip(textClip(QStringLiteral("x%1").arg(i)), 2);
        QVERIFY(!m_db.loadFormats(keep).isEmpty());
        QCOMPARE(m_db.clipCount(), 3); // 2 prunable + the protected one
    }

    void searchAndPaging()
    {
        for (int i = 0; i < 250; ++i)
            m_db.insertClip(textClip(QStringLiteral("item %1").arg(i)), 1000);
        m_db.insertClip(textClip(QStringLiteral("100% sure_thing")), 1000);
        QCOMPARE(m_db.list(QString(), 100, 0).size(), 100);
        QCOMPARE(m_db.list(QString(), 100, 200).size(), 51);
        QCOMPARE(m_db.list(QStringLiteral("100%"), 10, 0).size(), 1);  // % is escaped
        QCOMPARE(m_db.list(QStringLiteral("sure_"), 10, 0).size(), 1); // _ is escaped
        QCOMPARE(m_db.list(QStringLiteral("item 24"), 100, 0).size(), 11); // 24, 240..249
    }

    void cfHtmlRoundTrip()
    {
        const QString html = QStringLiteral("<b>héllo 🎉</b> <i>x</i>");
        const QByteArray cf = ClipFormats::encodeCfHtml(html);
        QVERIFY(cf.startsWith("Version:0.9\r\nStartHTML:"));

        auto offset = [&](const char *key) {
            const qsizetype p = cf.indexOf(key);
            return cf.mid(p + qstrlen(key), 10).toInt();
        };
        QCOMPARE(offset("StartHTML:"), cf.indexOf("<html"));
        QCOMPARE(offset("EndHTML:"), cf.size());
        QCOMPARE(cf.mid(offset("StartFragment:"), offset("EndFragment:") - offset("StartFragment:")), html.toUtf8());

        QCOMPARE(ClipFormats::decodeCfHtmlFragment(cf), html);
        QVERIFY(ClipFormats::decodeCfHtml(cf).contains(html));
        QVERIFY(ClipFormats::decodeCfHtml(cf).startsWith(QStringLiteral("<html>")));

        const qint64 id = m_db.insertClip({{ClipFormats::Html, cf}});
        QCOMPARE(m_db.loadFormats(id).first().data, cf);
    }

    void fileDescription()
    {
        const QList<ClipFormat> one{{ClipFormats::UriList, ClipFormats::encodeUriList({QStringLiteral("file:///tmp/a%20b.txt")})}};
        QCOMPARE(ClipFormats::describe(one), QStringLiteral("Copied File - a b.txt - /tmp/a b.txt"));
        QStringList many;
        for (int i = 0; i < 7; ++i)
            many << QStringLiteral("file:///tmp/f%1").arg(i);
        const QString d = ClipFormats::describe({{ClipFormats::UriList, ClipFormats::encodeUriList(many)}});
        QVERIFY(d.startsWith(QStringLiteral("Copied Files - ")));
        QCOMPARE(d.count(QLatin1Char('\n')), 4); // 5 lines max
    }

    void longTextDescriptionTruncated()
    {
        const qint64 id = m_db.insertClip(textClip(QString(2000, QLatin1Char('a'))));
        QCOMPARE(m_db.list(QString(), 1, 0).first().text.size(), 500);
        QCOMPARE(ClipFormats::textOf(m_db.loadFormats(id)).size(), 2000);
    }

private:
    std::unique_ptr<QTemporaryDir> m_dir;
    Database m_db;
};

QTEST_GUILESS_MAIN(TstDatabase)
#include "tst_database.moc"
