#pragma once
#include <QByteArray>
#include <QtGlobal>

// Standard CRC-32 (polynomial 0xEDB88320, init 0xFFFFFFFF, final NOT), same as
// CCrc32Dynamic in the Windows code base. Can be run cumulatively over several buffers.
class Crc32
{
public:
    void update(const QByteArray &data);
    void update(const char *data, qsizetype size);
    quint32 value() const { return ~m_state; }

    static quint32 of(const QByteArray &data);

private:
    quint32 m_state = 0xFFFFFFFFu;
};
