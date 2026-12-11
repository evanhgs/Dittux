#include "ClipListModel.h"

ClipListModel::ClipListModel(Database *db, QObject *parent) : QAbstractListModel(parent), m_db(db) {}

int ClipListModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_rows.size());
}

QVariant ClipListModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_rows.size())
        return {};
    const ClipRow &row = m_rows.at(index.row());
    switch (role) {
    case Qt::DisplayRole:
        return row.text;
    case IdRole:
        return row.id;
    case HasImageRole:
        return row.hasImage;
    case DateRole:
        return row.date;
    case ThumbnailRole: {
        if (!row.hasImage)
            return {};
        if (const QPixmap *cached = m_thumbs.object(row.id))
            return *cached;
        const QImage img = ClipFormats::imageOf(
            m_db->loadFormats(row.id, {ClipFormats::Png, ClipFormats::Dib}));
        if (img.isNull())
            return {};
        auto *pm = new QPixmap(QPixmap::fromImage(img.scaledToHeight(kThumbnailHeight, Qt::SmoothTransformation)));
        m_thumbs.insert(row.id, pm);
        return *pm;
    }
    default:
        return {};
    }
}

bool ClipListModel::canFetchMore(const QModelIndex &parent) const
{
    return !parent.isValid() && !m_exhausted;
}

void ClipListModel::fetchMore(const QModelIndex &parent)
{
    if (parent.isValid() || m_exhausted)
        return;
    const QList<ClipRow> page = m_db->list(m_search, kPageSize, static_cast<int>(m_rows.size()));
    if (page.size() < kPageSize)
        m_exhausted = true;
    if (page.isEmpty())
        return;
    beginInsertRows({}, static_cast<int>(m_rows.size()), static_cast<int>(m_rows.size() + page.size() - 1));
    m_rows.append(page);
    endInsertRows();
}

void ClipListModel::setSearch(const QString &text)
{
    if (text == m_search)
        return;
    m_search = text;
    reload();
}

void ClipListModel::reload()
{
    beginResetModel();
    m_rows.clear();
    m_thumbs.clear();
    m_exhausted = false;
    const QList<ClipRow> page = m_db->list(m_search, kPageSize, 0);
    m_rows = page;
    m_exhausted = page.size() < kPageSize;
    endResetModel();
}

qint64 ClipListModel::idAt(int row) const
{
    return (row >= 0 && row < m_rows.size()) ? m_rows.at(row).id : -1;
}
