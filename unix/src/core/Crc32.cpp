#include "Crc32.h"

#include <array>

namespace {
std::array<quint32, 256> makeTable()
{
    std::array<quint32, 256> table{};
    for (quint32 i = 0; i < 256; ++i) {
        quint32 c = i;
        for (int j = 0; j < 8; ++j)
            c = (c & 1u) ? (c >> 1) ^ 0xEDB88320u : (c >> 1);
        table[i] = c;
    }
    return table;
}
} // namespace

void Crc32::update(const char *data, qsizetype size)
{
    static const std::array<quint32, 256> table = makeTable();
    for (qsizetype i = 0; i < size; ++i)
        m_state = (m_state >> 8) ^ table[(static_cast<quint8>(data[i]) ^ m_state) & 0xFFu];
}

void Crc32::update(const QByteArray &data)
{
    update(data.constData(), data.size());
}

quint32 Crc32::of(const QByteArray &data)
{
    Crc32 c;
    c.update(data);
    return c.value();
}
