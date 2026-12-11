#pragma once
#include <QByteArray>
#include <QImage>
#include <QMetaType>
#include <QStringList>
#include <QList>
#include <QString>

class QMimeData;

// One clipboard representation. Names follow Ditto's Windows conventions so the
// database stays compatible: "CF_UNICODETEXT", "PNG", "HTML Format",
// "Rich Text Format", "text/uri-list", plus "CF_DIB" / "CF_TEXT" read from Windows.
struct ClipFormat
{
    QString name;
    QByteArray data;
};
Q_DECLARE_METATYPE(ClipFormat)

namespace ClipFormats {

inline const QString UnicodeText = QStringLiteral("CF_UNICODETEXT");
inline const QString AnsiText = QStringLiteral("CF_TEXT");
inline const QString Png = QStringLiteral("PNG");
inline const QString Dib = QStringLiteral("CF_DIB");
inline const QString Html = QStringLiteral("HTML Format");
inline const QString Rtf = QStringLiteral("Rich Text Format");
inline const QString UriList = QStringLiteral("text/uri-list");

// UTF-16LE with a 2-byte null terminator (Windows CF_UNICODETEXT layout).
QByteArray encodeUnicodeText(const QString &text);
QString decodeUnicodeText(const QByteArray &data);

// Windows CF_HTML ("HTML Format"): header with byte offsets + UTF-8 body.
QByteArray encodeCfHtml(const QString &html);
QString decodeCfHtml(const QByteArray &data);          // full document (StartHTML..EndHTML)
QString decodeCfHtmlFragment(const QByteArray &data);  // StartFragment..EndFragment

// text/uri-list helpers (UTF-8, CRLF separated).
QByteArray encodeUriList(const QStringList &urls);
QStringList decodeUriList(const QByteArray &data);

// BITMAPINFO (no file header) -> QImage, by prepending a BITMAPFILEHEADER.
QImage imageFromDib(const QByteArray &dib);

QList<ClipFormat> fromMimeData(const QMimeData *mime);
QMimeData *toMimeData(const QList<ClipFormat> &formats); // caller owns

const ClipFormat *find(const QList<ClipFormat> &formats, const QString &name);
QString describe(const QList<ClipFormat> &formats);
QString textOf(const QList<ClipFormat> &formats);
QImage imageOf(const QList<ClipFormat> &formats);

} // namespace ClipFormats
