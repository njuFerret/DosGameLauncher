#pragma once
#include <QString>

// Returns lowercase pinyin initials for Chinese text (GB2312 boundary method),
// ASCII letters/digits are kept as-is, other characters are skipped.
QString pinyinInitials(const QString &text);
