#pragma once
#include <QString>

/**
 * @brief 返回中文文本的小写拼音首字母（GB2312 边界法）。
 * @details ASCII 字母/数字原样保留为小写，其余字符跳过。
 */
QString pinyinInitials(const QString &text);
