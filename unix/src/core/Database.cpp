#include "Database.h"

#include "Crc32.h"

#include <QDateTime>

#include <sqlite3mc_amalgamation.h>

namespace {

// Small RAII prepared statement.
class Stmt
{
public:
    Stmt(sqlite3 *db, const char *sql)
    {
        if (sqlite3_prepare_v2(db, sql, -1, &m_stmt, nullptr) != SQLITE_OK)
            m_stmt = nullptr;
    }
    ~Stmt() { sqlite3_finalize(m_stmt); }
    Stmt(const Stmt &) = delete;
    Stmt &operator=(const Stmt &) = delete;

    bool ok() const { return m_stmt != nullptr; }
    void bind(int i, qint64 v) { sqlite3_bind_int64(m_stmt, i, v); }
    void bindText(int i, const QString &s)
    {
        const QByteArray u = s.toUtf8();
        sqlite3_bind_text(m_stmt, i, u.constData(), static_cast<int>(u.size()), SQLITE_TRANSIENT);
    }
    void bindBlob(int i, const QByteArray &b)
    {
        if (b.isEmpty())
            sqlite3_bind_zeroblob(m_stmt, i, 0);
        else
            sqlite3_bind_blob64(m_stmt, i, b.constData(), static_cast<sqlite3_uint64>(b.size()), SQLITE_TRANSIENT);
    }
    int step() { return m_stmt ? sqlite3_step(m_stmt) : SQLITE_MISUSE; }
    // Runs a statement that returns no rows.
    bool run() { return step() == SQLITE_DONE; }

    qint64 int64At(int c) const { return sqlite3_column_int64(m_stmt, c); }
    QString textAt(int c) const
    {
        return QString::fromUtf8(reinterpret_cast<const char *>(sqlite3_column_text(m_stmt, c)),
                                 sqlite3_column_bytes(m_stmt, c));
    }
    QByteArray blobAt(int c) const
    {
        return QByteArray(reinterpret_cast<const char *>(sqlite3_column_blob(m_stmt, c)),
                          sqlite3_column_bytes(m_stmt, c));
    }

private:
    sqlite3_stmt *m_stmt = nullptr;
};

// Scoped transaction: rolls back unless commit() succeeded.
class Transaction
{
public:
    explicit Transaction(sqlite3 *db) : m_db(db)
    {
        m_active = sqlite3_exec(db, "BEGIN IMMEDIATE", nullptr, nullptr, nullptr) == SQLITE_OK;
    }
    ~Transaction()
    {
        if (m_active)
            sqlite3_exec(m_db, "ROLLBACK", nullptr, nullptr, nullptr);
    }
    bool active() const { return m_active; }
    bool commit()
    {
        if (!m_active)
            return false;
        m_active = false;
        return sqlite3_exec(m_db, "COMMIT", nullptr, nullptr, nullptr) == SQLITE_OK;
    }

private:
    sqlite3 *m_db;
    bool m_active = false;
};

// Next clipOrder = max + 1, or 0 when the table is empty (mirrors CClip::GetNewOrder).
const char *kNextOrderSql = "(SELECT CASE WHEN COUNT(*) = 0 THEN 0 ELSE MAX(clipOrder) + 1 END FROM Main)";

} // namespace

Database::~Database() { close(); }

void Database::setError(const char *what) const
{
    m_error = QStringLiteral("%1: %2").arg(QString::fromUtf8(what),
                                           m_db ? QString::fromUtf8(sqlite3_errmsg(m_db)) : QStringLiteral("no database"));
}

bool Database::open(const QString &path)
{
    close();
    if (sqlite3_open_v2(path.toUtf8().constData(), &m_db,
                        SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE, nullptr) != SQLITE_OK) {
        setError("open");
        close();
        return false;
    }
    sqlite3_busy_timeout(m_db, 5000);
    if (!tableExists("Main") && !createSchema()) {
        close();
        return false;
    }
    return true;
}

void Database::close()
{
    if (m_db) {
        sqlite3_close(m_db);
        m_db = nullptr;
    }
}

bool Database::exec(const QString &sql)
{
    char *err = nullptr;
    if (sqlite3_exec(m_db, sql.toUtf8().constData(), nullptr, nullptr, &err) != SQLITE_OK) {
        m_error = QString::fromUtf8(err ? err : "sqlite error");
        sqlite3_free(err);
        return false;
    }
    return true;
}

qint64 Database::scalar(const QString &sql, bool *ok) const
{
    Stmt s(m_db, sql.toUtf8().constData());
    const bool good = s.ok() && s.step() == SQLITE_ROW;
    if (ok)
        *ok = good;
    return good ? s.int64At(0) : 0;
}

bool Database::tableExists(const char *name) const
{
    Stmt s(m_db, "SELECT 1 FROM sqlite_master WHERE type='table' AND name=?");
    s.bindText(1, QString::fromLatin1(name));
    return s.step() == SQLITE_ROW;
}

// Copied verbatim from CreateDB() in src/DatabaseUtilities.cpp.
bool Database::createSchema()
{
    static const char *const statements[] = {
        "PRAGMA auto_vacuum = 1",

        "CREATE TABLE Main("
        "lID INTEGER PRIMARY KEY AUTOINCREMENT, "
        "lDate INTEGER, "
        "mText TEXT, "
        "lShortCut INTEGER, "
        "lDontAutoDelete INTEGER, "
        "CRC INTEGER, "
        "bIsGroup INTEGER, "
        "lParentID INTEGER, "
        "QuickPasteText TEXT, "
        "clipOrder REAL, "
        "clipGroupOrder REAL, "
        "globalShortCut INTEGER, "
        "lastPasteDate INTEGER, "
        "stickyClipOrder REAL, "
        "stickyClipGroupOrder REAL, "
        "MoveToGroupShortCut INTEGER, "
        "GlobalMoveToGroupShortCut INTEGER);",

        "CREATE TABLE Data("
        "lID INTEGER PRIMARY KEY AUTOINCREMENT, "
        "lParentID INTEGER, "
        "strClipBoardFormat TEXT, "
        "ooData BLOB);",

        "CREATE TABLE Types("
        "lID INTEGER PRIMARY KEY AUTOINCREMENT, "
        "TypeText TEXT);",

        "CREATE UNIQUE INDEX Main_ID on Main(lID ASC)",
        "CREATE UNIQUE INDEX Data_ID on Data(lID ASC)",
        "CREATE INDEX Main_ClipOrder on Main(clipOrder DESC)",
        "CREATE INDEX Main_ClipGroupOrder on Main(clipGroupOrder DESC)",
        "CREATE INDEX Main_ParentId on Main(lParentID DESC)",
        "CREATE INDEX Main_IsGroup on Main(bIsGroup DESC)",

        "CREATE TRIGGER delete_data_trigger BEFORE DELETE ON Main FOR EACH ROW\n"
        "BEGIN\n"
        "INSERT INTO MainDeletes VALUES(old.lID, datetime('now'));\n"
        "END\n",

        "CREATE TABLE CopyBuffers("
        "lID INTEGER PRIMARY KEY AUTOINCREMENT, "
        "lClipID INTEGER, "
        "lCopyBuffer INTEGER)",

        "CREATE TABLE MainDeletes("
        "clipID INTEGER,"
        "modifiedDate)",

        "CREATE TRIGGER MainDeletes_delete_data_trigger BEFORE DELETE ON MainDeletes FOR EACH ROW\n"
        "BEGIN\n"
        "DELETE FROM CopyBuffers WHERE lClipID = old.clipID;\n"
        "DELETE FROM Data WHERE lParentID = old.clipID;\n"
        "END\n",

        "CREATE INDEX Data_ParentId_Format ON Data(lParentID COLLATE BINARY ASC, strClipBoardFormat COLLATE NOCASE ASC);",

        "CREATE INDEX IF NOT EXISTS Main_TopLevelParentID ON Main(lParentId ASC, stickyClipOrder DESC, bIsGroup ASC, clipOrder DESC);",
        "CREATE INDEX IF NOT EXISTS Main_TopLevel ON Main(stickyClipOrder DESC, bIsGroup ASC, clipOrder DESC);",
        "CREATE INDEX IF NOT EXISTS Main_InGroup2 ON Main(lParentId ASC, stickyClipGroupOrder DESC, bIsGroup ASC, clipGroupOrder DESC);",

        "CREATE INDEX IF NOT EXISTS Main_ShortCut2 on Main(lShortCut DESC, globalShortCut DESC)",
        "CREATE INDEX IF NOT EXISTS Main_MoveToGroup on Main(MoveToGroupShortCut DESC, GlobalMoveToGroupShortCut DESC)",
        "CREATE INDEX IF NOT EXISTS Main_CRC on Main(CRC ASC)",
    };

    for (const char *sql : statements) {
        char *err = nullptr;
        if (sqlite3_exec(m_db, sql, nullptr, nullptr, &err) != SQLITE_OK) {
            m_error = QStringLiteral("schema: %1").arg(QString::fromUtf8(err ? err : "error"));
            sqlite3_free(err);
            return false;
        }
    }
    return true;
}

qint64 Database::insertClip(const QList<ClipFormat> &formats, int maxClips)
{
    if (!m_db || formats.isEmpty())
        return -1;

    // CRC over every format's bytes, cumulatively, in order (CClip::GenerateCRC).
    Crc32 crc;
    for (const ClipFormat &f : formats)
        crc.update(f.data);
    const qint64 crcValue = static_cast<qint32>(crc.value()); // stored signed, like Ditto's %d

    Transaction tx(m_db);
    if (!tx.active()) {
        setError("begin");
        return -1;
    }

    // Duplicate: bump to the top instead of inserting.
    {
        Stmt find(m_db, "SELECT lID FROM Main WHERE CRC = ? LIMIT 1");
        find.bind(1, crcValue);
        if (find.step() == SQLITE_ROW) {
            const qint64 existing = find.int64At(0);
            Stmt bump(m_db, (QByteArray("UPDATE Main SET clipOrder = ") + kNextOrderSql + " WHERE lID = ?").constData());
            bump.bind(1, existing);
            if (!bump.run()) {
                setError("bump");
                return -1;
            }
            if (!tx.commit()) {
                setError("commit");
                return -1;
            }
            return existing;
        }
    }

    const qint64 now = QDateTime::currentSecsSinceEpoch();
    const QByteArray insertMain =
        QByteArray("INSERT INTO Main(lDate, mText, lShortCut, lDontAutoDelete, CRC, bIsGroup, lParentID, "
                   "QuickPasteText, clipOrder, clipGroupOrder, globalShortCut, lastPasteDate, "
                   "stickyClipOrder, stickyClipGroupOrder, MoveToGroupShortCut, GlobalMoveToGroupShortCut) "
                   "VALUES(?, ?, 0, 0, ?, 0, -1, '', ")
        + kNextOrderSql + ", 0, 0, ?, -2147483647, -2147483647, 0, 0)";
    Stmt ins(m_db, insertMain.constData());
    ins.bind(1, now);
    ins.bindText(2, ClipFormats::describe(formats));
    ins.bind(3, crcValue);
    ins.bind(4, now);
    if (!ins.run()) {
        setError("insert Main");
        return -1;
    }
    const qint64 id = sqlite3_last_insert_rowid(m_db);

    for (const ClipFormat &f : formats) {
        Stmt d(m_db, "insert into Data values (NULL, ?, ?, ?)");
        d.bind(1, id);
        d.bindText(2, f.name);
        d.bindBlob(3, f.data);
        if (!d.run()) {
            setError("insert Data");
            return -1;
        }
    }

    if (!pruneTo(maxClips))
        return -1;
    if (!tx.commit()) {
        setError("commit");
        return -1;
    }
    return id;
}

bool Database::pruneTo(int maxClips)
{
    if (maxClips <= 0)
        return true;
    Stmt del(m_db,
             "DELETE FROM Main WHERE lID IN (SELECT lID FROM Main "
             "WHERE bIsGroup = 0 AND lDontAutoDelete = 0 AND stickyClipOrder = -2147483647 "
             "ORDER BY clipOrder DESC LIMIT -1 OFFSET ?)");
    del.bind(1, maxClips);
    if (!del.run()) {
        setError("prune");
        return false;
    }
    if (sqlite3_changes(m_db) > 0) {
        // Main's trigger only queues ids in MainDeletes; emptying it removes Data/CopyBuffers.
        Stmt purge(m_db, "DELETE FROM MainDeletes");
        if (!purge.run()) {
            setError("purge");
            return false;
        }
    }
    return true;
}

bool Database::deleteClip(qint64 id)
{
    if (!m_db)
        return false;
    Transaction tx(m_db);
    Stmt del(m_db, "DELETE FROM Main WHERE lID = ?");
    del.bind(1, id);
    if (!tx.active() || !del.run()) {
        setError("delete");
        return false;
    }
    Stmt purge(m_db, "DELETE FROM MainDeletes");
    if (!purge.run()) {
        setError("purge");
        return false;
    }
    return tx.commit();
}

qint64 Database::deleteAll()
{
    if (!m_db)
        return -1;
    qint64 deleted = 0;
    {
        Transaction tx(m_db);
        Stmt del(m_db, "DELETE FROM Main WHERE bIsGroup = 0");
        if (!tx.active() || !del.run()) {
            setError("delete all");
            return -1;
        }
        deleted = sqlite3_changes(m_db);
        Stmt purge(m_db, "DELETE FROM MainDeletes");
        if (!purge.run()) {
            setError("purge");
            return -1;
        }
        if (!tx.commit()) {
            setError("commit");
            return -1;
        }
    }
    // Once the statements are finalized: VACUUM rewrites the file without the freed pages.
    if (sqlite3_exec(m_db, "VACUUM", nullptr, nullptr, nullptr) != SQLITE_OK)
        setError("vacuum");
    return deleted;
}

QList<ClipFormat> Database::loadFormats(qint64 id, const QStringList &onlyNames) const
{
    QList<ClipFormat> out;
    if (!m_db)
        return out;
    Stmt s(m_db, "SELECT strClipBoardFormat, ooData FROM Data WHERE lParentID = ? ORDER BY lID");
    s.bind(1, id);
    while (s.step() == SQLITE_ROW) {
        ClipFormat f{s.textAt(0), s.blobAt(1)};
        if (!onlyNames.isEmpty() && !onlyNames.contains(f.name, Qt::CaseInsensitive))
            continue;
        out.append(std::move(f));
    }
    return out;
}

QList<ClipRow> Database::list(const QString &search, int limit, int offset) const
{
    QList<ClipRow> rows;
    if (!m_db)
        return rows;

    QByteArray sql =
        "SELECT lID, mText, lDate, EXISTS(SELECT 1 FROM Data WHERE Data.lParentID = Main.lID "
        "AND strClipBoardFormat IN ('PNG','CF_DIB')) FROM Main WHERE bIsGroup = 0";
    const bool filtered = !search.isEmpty();
    if (filtered)
        sql += " AND mText LIKE ? ESCAPE '\\'";
    sql += " ORDER BY stickyClipOrder DESC, clipOrder DESC LIMIT ? OFFSET ?";

    Stmt s(m_db, sql.constData());
    int i = 1;
    if (filtered) {
        QString escaped = search;
        escaped.replace(QLatin1Char('\\'), QStringLiteral("\\\\"));
        escaped.replace(QLatin1Char('%'), QStringLiteral("\\%"));
        escaped.replace(QLatin1Char('_'), QStringLiteral("\\_"));
        s.bindText(i++, QLatin1Char('%') + escaped + QLatin1Char('%'));
    }
    s.bind(i++, limit);
    s.bind(i++, offset);
    while (s.step() == SQLITE_ROW) {
        ClipRow r;
        r.id = s.int64At(0);
        r.text = s.textAt(1);
        r.date = s.int64At(2);
        r.hasImage = s.int64At(3) != 0;
        rows.append(std::move(r));
    }
    return rows;
}

qint64 Database::clipCount() const
{
    return scalar(QStringLiteral("SELECT COUNT(*) FROM Main WHERE bIsGroup = 0"));
}
