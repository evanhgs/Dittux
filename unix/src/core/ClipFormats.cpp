#include "ClipFormats.h"

#include <QBuffer>
#include <QFileInfo>
#include <QRegularExpression>
#include <QMimeData>
#include <QStringList>
#include <QUrl>

#include <cstring>

namespace ClipFormats {

QByteArray encodeUnicodeText(const QString &text)
{
    QByteArray out;
    out.reserve(static_cast<qsizetype>(text.size()) * 2 + 2);
    for (QChar c : text) {
        const ushort u = c.unicode();
        out.append(static_cast<char>(u & 0xFF));
        out.append(static_cast<char>(u >> 8));
    }
    out.append('\0');
    out.append('\0');
    return out;
}

QString decodeUnicodeText(const QByteArray &data)
{
    QString out;
    const qsizetype units = data.size() / 2;
    out.reserve(units);
    const auto *p = reinterpret_cast<const uchar *>(data.constData());
    for (qsizetype i = 0; i < units; ++i) {
        const ushort u = static_cast<ushort>(p[2 * i] | (p[2 * i + 1] << 8));
        if (u == 0)
            break;
        out.append(QChar(u));
    }
    return out;
}

// ---------------------------------------------------------------- CF_HTML

namespace {
const QByteArray kStartMarker = "<!--StartFragment-->";
const QByteArray kEndMarker = "<!--EndFragment-->";

QByteArray cfHtmlHeader(int startHtml, int endHtml, int startFragment, int endFragment)
{
    auto num = [](int v) { return QByteArray::number(v).rightJustified(10, '0'); };
    return "Version:0.9\r\nStartHTML:" + num(startHtml) + "\r\nEndHTML:" + num(endHtml)
        + "\r\nStartFragment:" + num(startFragment) + "\r\nEndFragment:" + num(endFragment) + "\r\n";
}

// Returns -1 when the key is missing.
int cfHtmlOffset(const QByteArray &data, const QByteArray &key)
{
    const qsizetype pos = data.indexOf(key + ":");
    if (pos < 0 || pos > 512)
        return -1;
    const qsizetype start = pos + key.size() + 1;
    qsizetype end = start;
    while (end < data.size() && data[end] >= '0' && data[end] <= '9')
        ++end;
    bool ok = false;
    const int v = data.mid(start, end - start).toInt(&ok);
    return ok ? v : -1;
}
} // namespace

QByteArray encodeCfHtml(const QString &html)
{
    const QByteArray body = html.toUtf8();
    QByteArray doc;
    if (body.contains(kStartMarker) && body.contains(kEndMarker))
        doc = body;
    else
        doc = "<html><body>\r\n" + kStartMarker + body + kEndMarker + "\r\n</body></html>";

    const int headerLen = static_cast<int>(cfHtmlHeader(0, 0, 0, 0).size());
    const int startFragment = headerLen + static_cast<int>(doc.indexOf(kStartMarker)) + static_cast<int>(kStartMarker.size());
    const int endFragment = headerLen + static_cast<int>(doc.indexOf(kEndMarker));
    return cfHtmlHeader(headerLen, headerLen + static_cast<int>(doc.size()), startFragment, endFragment) + doc;
}

QString decodeCfHtml(const QByteArray &data)
{
    int start = cfHtmlOffset(data, "StartHTML");
    int end = cfHtmlOffset(data, "EndHTML");
    if (start < 0 || start > data.size()) {
        const qsizetype p = data.indexOf("<html");
        start = p >= 0 ? static_cast<int>(p) : 0;
    }
    if (end < start || end > data.size())
        end = static_cast<int>(data.size());
    QByteArray slice = data.mid(start, end - start);
    while (slice.endsWith('\0'))
        slice.chop(1);
    return QString::fromUtf8(slice);
}

QString decodeCfHtmlFragment(const QByteArray &data)
{
    const int start = cfHtmlOffset(data, "StartFragment");
    const int end = cfHtmlOffset(data, "EndFragment");
    if (start >= 0 && end >= start && end <= data.size())
        return QString::fromUtf8(data.mid(start, end - start));
    return decodeCfHtml(data);
}

// -------------------------------------------------------------- uri-list

QByteArray encodeUriList(const QStringList &urls)
{
    return urls.join(QStringLiteral("\r\n")).toUtf8();
}

QStringList decodeUriList(const QByteArray &data)
{
    QStringList out;
    const QStringList lines = QString::fromUtf8(data).split(QRegularExpression(QStringLiteral("[\r\n]+")), Qt::SkipEmptyParts);
    for (const QString &l : lines) {
        const QString t = l.trimmed();
        if (!t.isEmpty() && !t.startsWith(QLatin1Char('#')))
            out << t;
    }
    return out;
}

// -------------------------------------------------------------------- DIB

QImage imageFromDib(const QByteArray &dib)
{
    if (dib.size() < 40)
        return {};
    auto u32 = [&](int off) {
        quint32 v;
        std::memcpy(&v, dib.constData() + off, 4);
        return v; // little endian hosts only (x86_64 / arm64)
    };
    auto u16 = [&](int off) {
        quint16 v;
        std::memcpy(&v, dib.constData() + off, 2);
        return v;
    };
    const quint32 headerSize = u32(0);
    const quint16 bitCount = u16(14);
    const quint32 compression = u32(16);
    quint32 colorsUsed = u32(32);

    quint32 paletteBytes = 0;
    if (bitCount <= 8) {
        if (colorsUsed == 0)
            colorsUsed = 1u << bitCount;
        paletteBytes = colorsUsed * 4;
    } else if (colorsUsed) {
        paletteBytes = colorsUsed * 4;
    }
    if (compression == 3 /*BI_BITFIELDS*/ && headerSize == 40)
        paletteBytes += 12;

    const quint32 offBits = 14 + headerSize + paletteBytes;
    const quint32 fileSize = 14 + static_cast<quint32>(dib.size());
    QByteArray bmp;
    bmp.reserve(dib.size() + 14);
    bmp.append("BM", 2);
    bmp.append(reinterpret_cast<const char *>(&fileSize), 4);
    bmp.append(4, '\0');
    bmp.append(reinterpret_cast<const char *>(&offBits), 4);
    bmp.append(dib);

    QImage img;
    img.loadFromData(bmp, "BMP");
    return img;
}

// ---------------------------------------------------------------- QMimeData

QList<ClipFormat> fromMimeData(const QMimeData *mime)
{
    QList<ClipFormat> out;
    if (!mime)
        return out;

    if (mime->hasUrls()) {
        QStringList urls;
        for (const QUrl &u : mime->urls())
            if (u.isLocalFile())
                urls << u.toString(QUrl::FullyEncoded);
        if (!urls.isEmpty()) {
            out.append({UriList, encodeUriList(urls)});
            return out; // like the macOS watcher: files only
        }
    }
    if (mime->hasText() && !mime->text().isEmpty())
        out.append({UnicodeText, encodeUnicodeText(mime->text())});
    if (mime->hasHtml() && !mime->html().isEmpty())
        out.append({Html, encodeCfHtml(mime->html())});
    if (mime->hasFormat(QStringLiteral("text/rtf")))
        out.append({Rtf, mime->data(QStringLiteral("text/rtf"))});
    if (mime->hasFormat(QStringLiteral("image/png"))) {
        out.append({Png, mime->data(QStringLiteral("image/png"))});
    } else if (mime->hasImage()) {
        const QImage img = qvariant_cast<QImage>(mime->imageData());
        if (!img.isNull()) {
            QByteArray png;
            QBuffer buf(&png);
            buf.open(QIODevice::WriteOnly);
            img.save(&buf, "PNG");
            out.append({Png, png});
        }
    }
    return out;
}

QMimeData *toMimeData(const QList<ClipFormat> &formats)
{
    auto *mime = new QMimeData;
    const ClipFormat *uris = find(formats, UriList);
    if (uris) {
        QList<QUrl> urls;
        for (const QString &u : decodeUriList(uris->data))
            urls << QUrl(u);
        mime->setUrls(urls);
        return mime;
    }
    const QString text = textOf(formats);
    if (!text.isEmpty())
        mime->setText(text);
    if (const ClipFormat *h = find(formats, Html))
        mime->setHtml(decodeCfHtml(h->data));
    if (const ClipFormat *r = find(formats, Rtf))
        mime->setData(QStringLiteral("text/rtf"), r->data);
    const QImage img = imageOf(formats);
    if (!img.isNull())
        mime->setImageData(img);
    return mime;
}

// ------------------------------------------------------------- queries

const ClipFormat *find(const QList<ClipFormat> &formats, const QString &name)
{
    for (const ClipFormat &f : formats)
        if (f.name.compare(name, Qt::CaseInsensitive) == 0)
            return &f;
    return nullptr;
}

QString textOf(const QList<ClipFormat> &formats)
{
    if (const ClipFormat *f = find(formats, UnicodeText))
        return decodeUnicodeText(f->data);
    if (const ClipFormat *f = find(formats, AnsiText)) {
        QByteArray d = f->data;
        const qsizetype nul = d.indexOf('\0');
        if (nul >= 0)
            d.truncate(nul);
        return QString::fromLatin1(d);
    }
    return {};
}

QImage imageOf(const QList<ClipFormat> &formats)
{
    if (const ClipFormat *f = find(formats, Png)) {
        QImage img;
        if (img.loadFromData(f->data, "PNG"))
            return img;
    }
    if (const ClipFormat *f = find(formats, Dib))
        return imageFromDib(f->data);
    return {};
}

QString describe(const QList<ClipFormat> &formats)
{
    if (formats.isEmpty())
        return {};

    if (const ClipFormat *f = find(formats, UriList)) {
        const QStringList urls = decodeUriList(f->data);
        QStringList files;
        for (const QString &u : urls) {
            const QUrl url(u);
            files << (url.isLocalFile() ? url.toLocalFile() : u);
        }
        if (!files.isEmpty()) {
            QStringList lines;
            for (int i = 0; i < files.size() && i < 5; ++i) {
                const QString &path = files.at(i);
                lines << QStringLiteral("%1 - %2").arg(QFileInfo(path).fileName(), path);
            }
            const QString prefix = files.size() == 1 ? QStringLiteral("Copied File - ")
                                                      : QStringLiteral("Copied Files - ");
            return prefix + lines.join(QLatin1Char('\n'));
        }
    }

    const QString text = textOf(formats);
    if (!text.isEmpty()) {
        QString d = text.left(500);
        if (d.size() == 500 && d.at(499).isHighSurrogate())
            d.chop(1);
        return d;
    }
    return formats.first().name;
}

} // namespace ClipFormats
