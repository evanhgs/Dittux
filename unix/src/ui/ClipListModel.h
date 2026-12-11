#pragma once
#include "core/Database.h"

#include <QAbstractListModel>
#include <QCache>
#include <QPixmap>

class ClipListModel : public QAbstractListModel
{
    Q_OBJECT
public:
    enum Roles {
        IdRole = Qt::UserRole + 1,
        HasImageRole,
        ThumbnailRole,
        DateRole,
    };

    explicit ClipListModel(Database *db, QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    bool canFetchMore(const QModelIndex &parent) const override;
    void fetchMore(const QModelIndex &parent) override;

    void setSearch(const QString &text);
    void reload();
    qint64 idAt(int row) const;

    static constexpr int kPageSize = 100;
    static constexpr int kThumbnailHeight = 64;

private:
    Database *m_db;
    QString m_search;
    QList<ClipRow> m_rows;
    bool m_exhausted = false;
    mutable QCache<qint64, QPixmap> m_thumbs{64};
};
