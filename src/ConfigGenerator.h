#pragma once

#include <QString>
#include <QStringList>
#include "Models.h"

namespace ConfigGenerator {

// Effective options: global settings + per-game override (data/overrides.json).
DisplayOptions optionsFor(const QString &identifier);
void saveOverride(const QString &identifier, const DisplayOptions &o);
void clearOverride(const QString &identifier);
bool hasOverride(const QString &identifier);

QString confPath(const QString &identifier);
QString bundleConfPath(const Game &g, const InstalledGame &ig);

// Builds the full DOSBox-X configuration text for a game.
QString buildConf(const Game &g, const InstalledGame &ig, QString *err = nullptr);

// Writes data/confs/<ascii>.conf. Returns false on IO error.
bool writeConf(const Game &g, const InstalledGame &ig, QString *err = nullptr);

QStringList defaultAutoexec(const Game &g, const InstalledGame &ig);
QStringList rewriteAutoexec(const QStringList &lines, const QString &gameRoot);

} // namespace ConfigGenerator
