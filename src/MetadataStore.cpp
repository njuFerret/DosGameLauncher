#include "MetadataStore.h"
#include "AppPaths.h"
#include "Pinyin.h"

#include <QFile>
#include <QSet>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QJsonValue>
#include <QDebug>

MetadataStore &MetadataStore::instance()
{
    static MetadataStore s;
    return s;
}

QString MetadataStore::cacheDir() const
{
    return AppPaths::cacheDir();
}

bool MetadataStore::validateGamesJson(const QByteArray &data, QString *err, int *countOut)
{
    QJsonParseError pe;
    QJsonDocument doc = QJsonDocument::fromJson(data, &pe);
    if (pe.error != QJsonParseError::NoError || !doc.isObject()) {
        if (err) *err = QStringLiteral("games.json 不是有效的 JSON：%1").arg(pe.errorString());
        return false;
    }
    QJsonValue gv = doc.object().value(QStringLiteral("games"));
    if (!gv.isObject()) {
        if (err) *err = QStringLiteral("games.json 缺少 games 字段");
        return false;
    }
    QJsonObject games = gv.toObject();
    if (games.size() < 1000) {
        if (err) *err = QStringLiteral("games.json 游戏数量异常（仅 %1 款）").arg(games.size());
        return false;
    }
    int valid = 0;
    for (auto it = games.begin(); it != games.end(); ++it) {
        QJsonObject o = it.value().toObject();
        if (!o.value(QStringLiteral("identifier")).toString().isEmpty()
            && !o.value(QStringLiteral("executable")).toString().isEmpty()) {
            ++valid;
        }
    }
    if (valid < games.size() * 9 / 10) {
        if (err) *err = QStringLiteral("games.json 数据结构异常（有效条目 %1 / %2）").arg(valid).arg(games.size());
        return false;
    }
    if (countOut) *countOut = games.size();
    return true;
}

bool MetadataStore::validateMetaJson(const QByteArray &data, QString *err, int *countOut)
{
    QJsonParseError pe;
    QJsonDocument doc = QJsonDocument::fromJson(data, &pe);
    if (pe.error != QJsonParseError::NoError || !doc.isObject()) {
        if (err) *err = QStringLiteral("meta.json 不是有效的 JSON：%1").arg(pe.errorString());
        return false;
    }
    QJsonValue gv = doc.object().value(QStringLiteral("games"));
    if (!gv.isArray()) {
        if (err) *err = QStringLiteral("meta.json 缺少 games 数组");
        return false;
    }
    QJsonArray arr = gv.toArray();
    if (arr.size() < 1000) {
        if (err) *err = QStringLiteral("meta.json 游戏数量异常（仅 %1 款）").arg(arr.size());
        return false;
    }
    int valid = 0;
    for (const QJsonValue &v : arr) {
        QJsonObject o = v.toObject();
        if (!o.value(QStringLiteral("identifier")).toString().isEmpty()
            && !o.value(QStringLiteral("binary_jsdos")).toString().isEmpty()) {
            ++valid;
        }
    }
    if (valid < arr.size() * 9 / 10) {
        if (err) *err = QStringLiteral("meta.json 数据结构异常（有效条目 %1 / %2）").arg(valid).arg(arr.size());
        return false;
    }
    if (countOut) *countOut = arr.size();
    return true;
}

bool MetadataStore::loadFromCache(QString *err)
{
    clear();
    const QString gamesPath = cacheDir() + QStringLiteral("/games.json");
    const QString metaPath = cacheDir() + QStringLiteral("/meta.json");

    QFile gf(gamesPath);
    if (!gf.exists()) {
        if (err) *err = QStringLiteral("缺少缓存文件：%1").arg(gamesPath);
        return false;
    }
    if (!gf.open(QIODevice::ReadOnly)) {
        if (err) *err = QStringLiteral("无法读取 %1").arg(gamesPath);
        return false;
    }
    const QByteArray gamesData = gf.readAll();
    gf.close();
    if (!validateGamesJson(gamesData, err)) return false;

    QJsonObject gamesObj = QJsonDocument::fromJson(gamesData).object().value(QStringLiteral("games")).toObject();

    // Preserve the repository order: the JSON text lists "identifier" fields in file order.
    QStringList orderedIds;
    {
        const QByteArray key = "\"identifier\"";
        int pos = 0;
        while (true) {
            int k = gamesData.indexOf(key, pos);
            if (k < 0) break;
            int colon = gamesData.indexOf(':', k + key.size());
            if (colon < 0) break;
            int q1 = gamesData.indexOf('"', colon);
            if (q1 < 0) break;
            int q2 = q1 + 1;
            while (q2 < gamesData.size()) {
                if (gamesData.at(q2) == '\\') { q2 += 2; continue; }
                if (gamesData.at(q2) == '"') break;
                ++q2;
            }
            if (q2 >= gamesData.size()) break;
            QByteArray raw = gamesData.mid(q1, q2 - q1 + 1);
            QJsonDocument tmp = QJsonDocument::fromJson("[" + raw + "]");
            if (tmp.isArray() && !tmp.array().isEmpty()) {
                QString id = tmp.array().at(0).toString();
                if (!id.isEmpty()) orderedIds.append(id);
            }
            pos = q2 + 1;
        }
    }

    // Parse meta.json if available (descriptions, cover hash, binary hash).
    struct MetaEntry { QString cover; QString binary; QString desc; };
    QHash<QString, MetaEntry> meta;
    QFile mf(metaPath);
    if (mf.exists() && mf.open(QIODevice::ReadOnly)) {
        QByteArray metaData = mf.readAll();
        mf.close();
        if (validateMetaJson(metaData)) {
            m_hasMeta = true;
            const QJsonArray arr = QJsonDocument::fromJson(metaData).object().value(QStringLiteral("games")).toArray();
            for (const QJsonValue &v : arr) {
                QJsonObject o = v.toObject();
                MetaEntry e;
                e.cover = o.value(QStringLiteral("image")).toString();
                e.binary = o.value(QStringLiteral("binary_jsdos")).toString();
                QJsonObject d = o.value(QStringLiteral("description")).toObject();
                e.desc = d.value(QStringLiteral("zh-Hans")).toString();
                meta.insert(o.value(QStringLiteral("identifier")).toString(), e);
            }
        }
    }

    auto makeGame = [&](const QString &id, int order) -> Game {
        QJsonObject o = gamesObj.value(id).toObject();
        Game g;
        g.identifier = o.value(QStringLiteral("identifier")).toString(id);
        QJsonObject nm = o.value(QStringLiteral("name")).toObject();
        g.nameZh = nm.value(QStringLiteral("zh-Hans")).toString();
        g.nameHant = nm.value(QStringLiteral("zh-Hant")).toString();
        g.nameEn = nm.value(QStringLiteral("en")).toString();
        if (g.nameZh.isEmpty()) g.nameZh = g.identifier;
        g.executable = o.value(QStringLiteral("executable")).toString();
        g.type = o.value(QStringLiteral("type")).toString();
        g.year = o.value(QStringLiteral("releaseYear")).toInt();
        g.filesize = static_cast<qint64>(o.value(QStringLiteral("filesize")).toDouble());
        g.coverFilename = o.value(QStringLiteral("coverFilename")).toString();
        g.img = o.value(QStringLiteral("img")).toString();
        g.cdrom = o.value(QStringLiteral("cdrom")).toString();
        g.floppy = o.value(QStringLiteral("floppy")).toString();
        QJsonObject km = o.value(QStringLiteral("keymaps")).toObject();
        QStringList kms;
        for (auto it = km.begin(); it != km.end(); ++it)
            kms << QStringLiteral("%1：%2").arg(it.key(), it.value().toString());
        g.keymaps = kms.join(QStringLiteral("   "));
        QJsonObject ch = o.value(QStringLiteral("cheats")).toObject();
        for (auto it = ch.begin(); it != ch.end(); ++it)
            g.cheats << QStringLiteral("%1 → %2").arg(it.key(), it.value().toString());
        const MetaEntry me = meta.value(id);
        g.coverImage = me.cover;
        g.binaryJsDos = me.binary;
        g.description = me.desc;
        g.order = order;
        g.pinyin = pinyinInitials(g.nameZh);
        return g;
    };

    QSet<QString> seen;
    int order = 0;
    for (const QString &id : orderedIds) {
        if (!gamesObj.contains(id) || seen.contains(id)) continue;
        seen.insert(id);
        m_games.append(makeGame(id, order++));
    }
    // Any game not captured by the scanner (should not happen) is appended at the end.
    for (auto it = gamesObj.begin(); it != gamesObj.end(); ++it) {
        if (seen.contains(it.key())) continue;
        m_games.append(makeGame(it.key(), order++));
    }

    m_index.clear();
    for (int i = 0; i < m_games.size(); ++i) m_index.insert(m_games.at(i).identifier, i);
    emit reloaded();
    return true;
}

void MetadataStore::clear()
{
    m_games.clear();
    m_index.clear();
    m_hasMeta = false;
}

const Game *MetadataStore::find(const QString &identifier) const
{
    auto it = m_index.constFind(identifier);
    if (it == m_index.constEnd()) return nullptr;
    return &m_games.at(it.value());
}

int MetadataStore::indexOf(const QString &identifier) const
{
    return m_index.value(identifier, -1);
}
