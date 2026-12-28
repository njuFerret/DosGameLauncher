#pragma once

#include <QString>
#include <QStringList>

namespace ZipUtil {

// Full archive validation: central directory + decompress every entry + CRC32 check.
bool verifyArchive(const QString &zipPath, QString *err = nullptr, int *entryCount = nullptr);

// Extract all entries into destDir. Every entry is CRC checked by miniz while extracting.
// Returns the number of extracted files.
int extractAll(const QString &zipPath, const QString &destDir, QString *err = nullptr);

// Extract entries under prefix (e.g. "mingw-build/mingw-sdl2/") into destDir, stripping the prefix.
int extractSubdir(const QString &zipPath, const QString &prefix, const QString &destDir, QString *err = nullptr);

QStringList listEntries(const QString &zipPath);

} // namespace ZipUtil
