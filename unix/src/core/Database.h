#pragma once
#include "ClipFormats.h"

#include <QList>
#include <QString>
#include <QStringList>

struct sqlite3;

struct ClipRow
{
    qint64 id = 0;
    QString text;
    qint64 date = 0;
    bool hasImage = false;
};

// RAII wrapper over a raw sqlite3 handle. The file format is identical to Windows Ditto.
class Database
{
public:
    Database() = default;
    ~Database();
    Database(const Database &) = delete;
    Database &operator=(const Database &) = delete;

    bool open(const QString &path);
    void close();
    bool isOpen() const { return m_db != nullptr; }
    QString lastError() const { return m_error; }

    // Inserts a clip (or, when the CRC already exists, moves the existing one to the top).
    // Returns the clip id or -1. Prunes to maxClips afterwards.
    qint64 insertClip(const QList<ClipFormat> &formats, int maxClips = 500);
    QList<ClipFormat> loadFormats(qint64 id, const QStringList &onlyNames = {}) const;
    bool deleteClip(qint64 id);
    // Deletes every clip (groups excepted) and compacts the file so the
    // deleted data does not linger on disk. Returns the number deleted, or -1.
    qint64 deleteAll();

    QList<ClipRow> list(const QString &search, int limit, int offset) const;
    qint64 clipCount() const;

    // Plain-SQL helpers (no parameters): used by tests and diagnostics.
    bool exec(const QString &sql);
    qint64 scalar(const QString &sql, bool *ok = nullptr) const;

    static constexpr int kInvalidSticky = -2147483647; // INVALID_STICKY in src/Misc.h

private:
    bool createSchema();
    bool tableExists(const char *name) const;
    bool pruneTo(int maxClips);
    void setError(const char *what) const;

    sqlite3 *m_db = nullptr;
    mutable QString m_error;
};
