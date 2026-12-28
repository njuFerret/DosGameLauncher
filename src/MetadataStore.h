#pragma once

#include <QObject>
#include <QVector>
#include <QHash>
#include <QString>
#include "Models.h"

class MetadataStore : public QObject {
    Q_OBJECT
public:
    static MetadataStore &instance();

    // Loads cache/games.json and (optional) cache/meta.json, validates them, merges.
    bool loadFromCache(QString *err = nullptr);
    void clear();

    const QVector<Game> &games() const { return m_games; }
    int count() const { return m_games.size(); }
    const Game *find(const QString &identifier) const;
    int indexOf(const QString &identifier) const;

    static bool validateGamesJson(const QByteArray &data, QString *err = nullptr, int *countOut = nullptr);
    static bool validateMetaJson(const QByteArray &data, QString *err = nullptr, int *countOut = nullptr);

    QString cacheDir() const;
    bool hasMeta() const { return m_hasMeta; }

signals:
    void reloaded();

private:
    MetadataStore() = default;
    QVector<Game> m_games;
    QHash<QString, int> m_index;
    bool m_hasMeta = false;
};
