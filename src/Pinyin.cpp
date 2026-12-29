#include "Pinyin.h"
#include <QVector>
#include <windows.h>

namespace {

struct Boundary {
    unsigned short code;
    QChar letter;
};

/** @brief GB2312 一级汉字按拼音排序，各首字母区间的起始机内码。 */
const unsigned short kBounds[] = {
    0xB0A1, 0xB0C5, 0xB2C1, 0xB4EE, 0xB6E8, 0xB7A2, 0xB8C1, 0xB9FE,
    0xBBEF, 0xBFA6, 0xC0AC, 0xC2B8, 0xC4C3, 0xC5B6, 0xC5F4, 0xC6DA,
    0xC8BB, 0xC8F6, 0xCBFB, 0xCDDA, 0xCEF5, 0xD1B9, 0xD4D1
};
const char kLetters[] = "abcdefghjklmnopqrstwxyz";

/** @brief 将 GBK 双字节机内码通过边界表映射为拼音首字母；越界返回空字符。 */
QChar initialForGbk(unsigned short code)
{
    if (code < 0xB0A1 || code > 0xD7F9) return QChar();
    int idx = -1;
    for (int i = 0; i < int(sizeof(kBounds) / sizeof(kBounds[0])); ++i) {
        if (code >= kBounds[i]) idx = i;
        else break;
    }
    if (idx < 0) return QChar();
    return QLatin1Char(kLetters[idx]);
}

} // namespace

QString pinyinInitials(const QString &text)
{
    if (text.isEmpty()) return QString();
    // Convert to GBK (code page 936) so we can use the GB2312 boundary table.
    int len = WideCharToMultiByte(936, 0, reinterpret_cast<const wchar_t *>(text.utf16()),
                                  int(text.size()), nullptr, 0, nullptr, nullptr);
    if (len <= 0) return QString();
    QByteArray gbk(len, 0);
    WideCharToMultiByte(936, 0, reinterpret_cast<const wchar_t *>(text.utf16()),
                        int(text.size()), gbk.data(), len, nullptr, nullptr);

    QString out;
    out.reserve(text.size());
    int i = 0;
    while (i < gbk.size()) {
        unsigned char c = static_cast<unsigned char>(gbk.at(i));
        if (c < 0x80) {
            QChar ch = QLatin1Char(char(c));
            if (ch.isLetterOrNumber()) out.append(ch.toLower());
            ++i;
        } else if (i + 1 < gbk.size()) {
            unsigned short code = static_cast<unsigned short>((c << 8) | static_cast<unsigned char>(gbk.at(i + 1)));
            QChar ini = initialForGbk(code);
            if (!ini.isNull()) out.append(ini);
            i += 2;
        } else {
            ++i;
        }
    }
    return out;
}
