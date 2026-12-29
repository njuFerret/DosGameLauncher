#include "ZipUtil.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QDebug>
#include <cstdio>

#include "miniz.h"

namespace {

/** @brief 将 miniz 错误码翻译为中文说明。 */
QString zipErrorText(int err)
{
    switch (err) {
    case MZ_ZIP_FILE_OPEN_FAILED: return QStringLiteral("无法打开压缩包");
    case MZ_ZIP_FILE_READ_FAILED: return QStringLiteral("读取压缩包失败");
    case MZ_ZIP_CRC_CHECK_FAILED: return QStringLiteral("CRC 校验失败，文件可能损坏");
    case MZ_ZIP_INVALID_HEADER_OR_CORRUPTED: return QStringLiteral("压缩包结构损坏");
    case MZ_ZIP_FILE_NOT_FOUND: return QStringLiteral("压缩包内条目不存在");
    case MZ_ZIP_UNSUPPORTED_METHOD:
        return QStringLiteral("不支持的压缩方法（仅支持 Deflate / Store，请勿使用 LZMA/BZip2 等重新压缩）");
    case MZ_ZIP_UNSUPPORTED_ENCRYPTION: return QStringLiteral("压缩包已加密，无法读取");
    case MZ_ZIP_FAILED_FINDING_CENTRAL_DIR:
    case MZ_ZIP_NOT_AN_ARCHIVE: return QStringLiteral("不是有效的 zip 压缩包");
    default: return QStringLiteral("压缩包错误（代码 %1）").arg(err);
    }
}

/**
 * @brief 校验并规范化 zip 条目相对路径，防范 Zip Slip（路径穿越）。
 * @return 路径安全时返回 true 并写入 clean；含绝对路径、盘符或 ".." 时返回 false。
 */
bool safeRelativePath(const QString &name, QString *clean)
{
    QString n = name;
    n.replace('\\', '/');
    if (n.startsWith('/') || n.contains(QStringLiteral(":"))) return false;
    const QStringList parts = n.split('/', Qt::SkipEmptyParts);
    QStringList out;
    for (const QString &p : parts) {
        if (p == QStringLiteral(".")) continue;
        if (p == QStringLiteral("..")) return false;
        out << p;
    }
    *clean = out.join('/');
    return true;
}

/**
 * @brief 用宽字符 _wfopen 打开 zip，支持中文文件名与中文安装目录。
 * @details miniz 自带文件助手使用窄 fopen()，在 Windows 非 ASCII 路径下会失败；
 *          这里先以宽字符打开 FILE*，再交给 miniz 通过 mz_zip_reader_init_cfile 读取。
 */
FILE *openZipFile(const QString &zipPath, QString *err)
{
    const QString native = QDir::toNativeSeparators(zipPath);
    FILE *fp = _wfopen(reinterpret_cast<const wchar_t *>(native.utf16()), L"rb");
    if (!fp && err) *err = zipErrorText(MZ_ZIP_FILE_OPEN_FAILED);
    return fp;
}

/** @brief 在已打开的 FILE* 上初始化 miniz zip 读取器。 */
bool openArchive(mz_zip_archive &za, FILE *fp, QString *err)
{
    memset(&za, 0, sizeof(za));
    if (!mz_zip_reader_init_cfile(&za, fp, 0, 0)) {
        if (err) *err = zipErrorText(mz_zip_get_last_error(&za));
        return false;
    }
    return true;
}

/**
 * @brief miniz 解压写盘回调：通过 QFile 写入（Unicode 安全目标路径），同时由 miniz 校验 CRC32。
 * @return 实际写入字节数，短写返回 0 以触发解压失败。
 */
size_t writeFileCallback(void *pOpaque, mz_uint64 /*file_ofs*/, const void *pBuf, size_t n)
{
    QFile *file = static_cast<QFile *>(pOpaque);
    const qint64 written = file->write(static_cast<const char *>(pBuf), qint64(n));
    return written == qint64(n) ? n : 0;
}

/** @brief 将指定条目解压到 destPath，失败时删除残留文件。 */
bool extractEntry(mz_zip_archive &za, mz_uint index, const QString &destPath)
{
    QDir().mkpath(QFileInfo(destPath).absolutePath());
    QFile out(destPath);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    const bool ok = mz_zip_reader_extract_to_callback(&za, index, &writeFileCallback, &out, 0) != MZ_FALSE;
    out.close();
    if (!ok) QFile::remove(destPath);
    return ok;
}

} // namespace

namespace ZipUtil {

bool verifyArchive(const QString &zipPath, QString *err, int *entryCount)
{
    FILE *fp = openZipFile(zipPath, err);
    if (!fp) return false;
    mz_zip_archive za;
    if (!openArchive(za, fp, err)) {
        fclose(fp);
        return false;
    }
    const bool ok = mz_zip_validate_archive(&za, 0) != MZ_FALSE;
    if (!ok && err) *err = zipErrorText(mz_zip_get_last_error(&za));
    if (entryCount) *entryCount = int(mz_zip_reader_get_num_files(&za));
    mz_zip_reader_end(&za);
    fclose(fp);
    return ok;
}

int extractAll(const QString &zipPath, const QString &destDir, QString *err)
{
    FILE *fp = openZipFile(zipPath, err);
    if (!fp) return -1;
    mz_zip_archive za;
    if (!openArchive(za, fp, err)) {
        fclose(fp);
        return -1;
    }
    QDir().mkpath(destDir);
    const mz_uint total = mz_zip_reader_get_num_files(&za);
    int extracted = 0;
    for (mz_uint i = 0; i < total; ++i) {
        mz_zip_archive_file_stat st;
        if (!mz_zip_reader_file_stat(&za, i, &st)) {
            if (err) *err = QStringLiteral("读取条目信息失败");
            mz_zip_reader_end(&za);
            fclose(fp);
            return -1;
        }
        QString rel;
        if (!safeRelativePath(QString::fromUtf8(st.m_filename), &rel)) {
            if (err) *err = QStringLiteral("压缩包包含不安全路径：%1").arg(QString::fromUtf8(st.m_filename));
            mz_zip_reader_end(&za);
            fclose(fp);
            return -1;
        }
        if (rel.isEmpty()) continue; // top-level entry
        const QString full = destDir + QLatin1Char('/') + rel;
        if (mz_zip_reader_is_file_a_directory(&za, i)) {
            QDir().mkpath(full);
            continue;
        }
        if (!extractEntry(za, i, full)) {
            if (err) *err = QStringLiteral("解压 %1 失败：%2").arg(rel, zipErrorText(mz_zip_get_last_error(&za)));
            mz_zip_reader_end(&za);
            fclose(fp);
            return -1;
        }
        ++extracted;
    }
    mz_zip_reader_end(&za);
    fclose(fp);
    return extracted;
}

int extractSubdir(const QString &zipPath, const QString &prefix, const QString &destDir, QString *err)
{
    FILE *fp = openZipFile(zipPath, err);
    if (!fp) return -1;
    mz_zip_archive za;
    if (!openArchive(za, fp, err)) {
        fclose(fp);
        return -1;
    }
    QDir().mkpath(destDir);
    QString pfx = prefix;
    if (!pfx.endsWith('/')) pfx += '/';
    const mz_uint total = mz_zip_reader_get_num_files(&za);
    int extracted = 0;
    for (mz_uint i = 0; i < total; ++i) {
        mz_zip_archive_file_stat st;
        if (!mz_zip_reader_file_stat(&za, i, &st)) continue;
        QString name = QString::fromUtf8(st.m_filename);
        name.replace('\\', '/');
        if (!name.startsWith(pfx, Qt::CaseInsensitive)) continue;
        QString rel;
        if (!safeRelativePath(name.mid(pfx.size()), &rel) || rel.isEmpty()) continue;
        const QString full = destDir + QLatin1Char('/') + rel;
        if (mz_zip_reader_is_file_a_directory(&za, i)) {
            QDir().mkpath(full);
            continue;
        }
        if (!extractEntry(za, i, full)) {
            if (err) *err = QStringLiteral("解压 %1 失败：%2").arg(rel, zipErrorText(mz_zip_get_last_error(&za)));
            mz_zip_reader_end(&za);
            fclose(fp);
            return -1;
        }
        ++extracted;
    }
    mz_zip_reader_end(&za);
    fclose(fp);
    if (extracted == 0) {
        if (err) *err = QStringLiteral("压缩包中未找到目录 %1").arg(prefix);
        return -1;
    }
    return extracted;
}

QStringList listEntries(const QString &zipPath)
{
    QStringList out;
    FILE *fp = openZipFile(zipPath, nullptr);
    if (!fp) return out;
    mz_zip_archive za;
    if (!openArchive(za, fp, nullptr)) {
        fclose(fp);
        return out;
    }
    const mz_uint total = mz_zip_reader_get_num_files(&za);
    for (mz_uint i = 0; i < total; ++i) {
        mz_zip_archive_file_stat st;
        if (mz_zip_reader_file_stat(&za, i, &st)) out << QString::fromUtf8(st.m_filename);
    }
    mz_zip_reader_end(&za);
    fclose(fp);
    return out;
}

} // namespace ZipUtil
