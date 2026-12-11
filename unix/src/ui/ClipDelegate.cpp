#include "ClipDelegate.h"
#include "ClipListModel.h"

#include <QFontMetrics>
#include <QPainter>
#include <QTextLayout>

namespace {

// Newlines become a visible marker; at most two wrapped lines, the last one elided.
QString twoLines(QString text, const QFont &font, int width)
{
    text = text.left(400);
    text.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    text.replace(QLatin1Char('\r'), QLatin1Char('\n'));
    text.replace(QLatin1Char('\t'), QLatin1Char(' '));
    text.replace(QLatin1Char('\n'), QStringLiteral(" ⏎ "));
    text = text.simplified();

    const QFontMetrics fm(font);
    QTextLayout layout(text, font);
    QTextOption opt;
    opt.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    layout.setTextOption(opt);

    QStringList lines;
    layout.beginLayout();
    for (int i = 0; i < 2; ++i) {
        QTextLine line = layout.createLine();
        if (!line.isValid())
            break;
        line.setLineWidth(width);
        const int end = line.textStart() + line.textLength();
        if (i == 1 && end < text.size())
            lines << fm.elidedText(text.mid(line.textStart()), Qt::ElideRight, width);
        else
            lines << text.mid(line.textStart(), line.textLength()).trimmed();
    }
    layout.endLayout();
    return lines.join(QLatin1Char('\n'));
}

} // namespace

void ClipDelegate::paint(QPainter *p, const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    p->save();
    const bool selected = option.state & QStyle::State_Selected;
    if (selected)
        p->fillRect(option.rect, option.palette.highlight());

    const QColor fg = option.palette.color(selected ? QPalette::HighlightedText : QPalette::Text);
    QColor dim = fg;
    dim.setAlpha(150);

    // Gutter with the quick-paste number for the first nine rows.
    if (index.row() < 9) {
        QFont f = option.font;
        f.setBold(true);
        p->setFont(f);
        p->setPen(dim);
        p->drawText(QRect(option.rect.left(), option.rect.top(), kGutterWidth, option.rect.height()),
                    Qt::AlignCenter, QString::number(index.row() + 1));
    }

    const QRect content = option.rect.adjusted(kGutterWidth + 4, 4, -8, -4);
    bool drawn = false;
    if (index.data(ClipListModel::HasImageRole).toBool()) {
        const QPixmap pm = index.data(ClipListModel::ThumbnailRole).value<QPixmap>();
        if (!pm.isNull()) {
            QPixmap scaled = pm;
            if (scaled.width() > content.width() || scaled.height() > content.height())
                scaled = pm.scaled(content.size(), Qt::KeepAspectRatio, Qt::SmoothTransformation);
            p->drawPixmap(content.left(), content.top() + (content.height() - scaled.height()) / 2, scaled);
            drawn = true;
        }
    }
    if (!drawn) {
        p->setFont(option.font);
        p->setPen(fg);
        const QString text = twoLines(index.data(Qt::DisplayRole).toString(), option.font, content.width());
        p->drawText(content, Qt::AlignVCenter | Qt::AlignLeft, text);
    }
    p->restore();
}

QSize ClipDelegate::sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    int h = 2 * QFontMetrics(option.font).lineSpacing() + 10;
    if (index.data(ClipListModel::HasImageRole).toBool())
        h = qMax(h, ClipListModel::kThumbnailHeight + 8);
    return QSize(0, h);
}
