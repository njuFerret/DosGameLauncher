#include "ConfigGenerator.h"
#include "AppPaths.h"
#include "InstallStore.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QRegularExpression>
#include <QSet>

namespace {

/** @brief 内置 DOSBox-X 基线配置，作为所有游戏配置的起点。 */
const char *kBaseConf = R"CONF([sdl]
autolock=true
fullscreen=false
fulldouble=false
fullresolution=original
windowresolution=1024x768
output=default
sensitivity=100
waitonerror=false
priority=higher,normal
usescancodes=true
vsync=false

[dosbox]
machine=svga_s3
captures=capture
memsize=16

[cpu]
core=auto
cputype=auto
cycles=auto
cycleup=10
cycledown=20

[mixer]
nosound=false
rate=44100
blocksize=1024
prebuffer=20

[render]
frameskip=0
aspect=true
scaler=none

[midi]
mpu401=intelligent
mididevice=default
midiconfig=

[sblaster]
sbtype=sb16
sbbase=220
irq=7
dma=1
hdma=5
sbmixer=true
oplmode=auto
oplemu=default
oplrate=44100

[gus]
gus=false
gusrate=44100
gusbase=240
gusirq=5
gusdma=3
ultradir=C:\ULTRASND

[speaker]
pcspeaker=true
pcrate=44100
tandy=auto
tandyrate=44100
disney=true

[joystick]
joysticktype=auto
timed=true
autofire=false
swap34=false
buttonwrap=false

[serial]
serial1=dummy
serial2=dummy
serial3=disabled
serial4=disabled

[dos]
xms=true
ems=true
umb=true
keyboardlayout=auto

[ipx]
ipx=false
)CONF";

/** @brief 解析后的 DOSBox-X 配置：保留节顺序、键值对顺序与 [autoexec] 行列表。 */
struct ParsedConf {
    QStringList sectionOrder;
    QMap<QString, QList<QPair<QString, QString>>> sections; // section -> ordered key/value pairs
    QStringList autoexec;
};

/**
 * @brief 轻量 INI 解析：节名与键名转小写，忽略注释与空行，[autoexec] 单独收集。
 * @param text 配置全文。
 * @return 解析结果 ParsedConf。
 */
ParsedConf parseConf(const QString &text)
{
    ParsedConf out;
    QString cur;
    const QStringList lines = text.split(QLatin1Char('\n'));
    bool inAutoexec = false;
    for (QString line : lines) {
        if (line.endsWith('\r')) line.chop(1);
        const QString t = line.trimmed();
        if (t.startsWith('[') && t.endsWith(']')) {
            cur = t.mid(1, t.size() - 2).trimmed().toLower();
            inAutoexec = (cur == QStringLiteral("autoexec"));
            if (!out.sections.contains(cur)) {
                out.sections.insert(cur, {});
                out.sectionOrder.append(cur);
            }
            continue;
        }
        if (inAutoexec) {
            out.autoexec.append(line);
            continue;
        }
        if (cur.isEmpty() || t.isEmpty() || t.startsWith('#') || t.startsWith(';')) continue;
        const int eq = line.indexOf('=');
        if (eq <= 0) continue;
        const QString k = line.left(eq).trimmed().toLower();
        const QString v = line.mid(eq + 1).trimmed();
        auto &list = out.sections[cur];
        bool replaced = false;
        for (auto &kv : list) {
            if (kv.first == k) { kv.second = v; replaced = true; break; }
        }
        if (!replaced) list.append({k, v});
    }
    return out;
}

/** @brief 设置某节某键的值；键不存在时追加，节不存在时新建。 */
void setKey(ParsedConf &c, const QString &section, const QString &key, const QString &value)
{
    if (!c.sections.contains(section)) {
        c.sections.insert(section, {});
        c.sectionOrder.append(section);
    }
    auto &list = c.sections[section];
    for (auto &kv : list) {
        if (kv.first == key) { kv.second = value; return; }
    }
    list.append({key, value});
}

/** @brief 读取某节某键的值，找到返回 true 并写入 value。 */
bool getKey(const ParsedConf &c, const QString &section, const QString &key, QString *value)
{
    if (!c.sections.contains(section)) return false;
    for (const auto &kv : c.sections.value(section)) {
        if (kv.first == key) { if (value) *value = kv.second; return true; }
    }
    return false;
}

/** @brief 在 baseDir 下按大小写不敏感逐级解析相对路径，返回实际存在的路径。 */
QString resolveCaseInsensitive(const QString &baseDir, const QString &rel)
{
    QString cur = baseDir;
    const QStringList parts = rel.split(QRegularExpression(QStringLiteral("[\\\\/]+")), Qt::SkipEmptyParts);
    for (const QString &part : parts) {
        if (part == QStringLiteral(".")) continue;
        if (part == QStringLiteral("..")) { cur = QFileInfo(cur).absolutePath(); continue; }
        QString exact = cur + QLatin1Char('/') + part;
        if (QFileInfo::exists(exact)) { cur = exact; continue; }
        // case-insensitive lookup
        const QDir d(cur);
        QString found;
        for (const QString &name : d.entryList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot)) {
            if (name.compare(part, Qt::CaseInsensitive) == 0) { found = name; break; }
        }
        cur = cur + QLatin1Char('/') + (found.isEmpty() ? part : found);
    }
    return QDir::cleanPath(cur);
}

/** @brief 按空格/制表符切分 autoexec 命令行为 token，支持双引号包裹含空格的路径。 */
QStringList tokenizeLine(const QString &line)
{
    QStringList tokens;
    QString cur;
    bool inQuote = false;
    bool hasToken = false;
    for (QChar c : line) {
        if (c == '"') {
            inQuote = !inQuote;
            hasToken = true;
            continue;
        }
        if (!inQuote && (c == ' ' || c == '\t')) {
            if (hasToken) { tokens.append(cur); cur.clear(); hasToken = false; }
            continue;
        }
        cur.append(c);
        hasToken = true;
    }
    if (hasToken) tokens.append(cur);
    return tokens;
}

/** @brief 将绝对路径转为原生分隔符并用双引号包裹，供 autoexec 使用。 */
QString quotePath(const QString &absPath)
{
    return QStringLiteral("\"%1\"").arg(QDir::toNativeSeparators(absPath));
}

/** @brief 将 autoexec 中的相对路径 token 解析为 gameRoot 下的绝对路径。 */
QString resolveRelativeToken(const QString &token, const QString &gameRoot)
{
    QString rel = token;
    rel.replace('\\', '/');
    while (rel.startsWith(QStringLiteral("./"))) rel = rel.mid(2);
    if (rel == QStringLiteral(".") || rel.isEmpty()) return gameRoot;
    return resolveCaseInsensitive(gameRoot, rel);
}

} // namespace

namespace ConfigGenerator {

QString confPath(const QString &identifier)
{
    return AppPaths::confDir() + QLatin1Char('/') + InstallStore::asciiDirName(identifier) + QStringLiteral(".conf");
}

QString bundleConfPath(const Game &g, const InstalledGame &ig)
{
    Q_UNUSED(g);
    const QString root = InstallStore::instance().gameRoot(ig.identifier);
    const QStringList candidates = {
        root + QStringLiteral("/.jsdos/dosbox.conf"),
        root + QStringLiteral("/.jsdos/DOSBOX.CONF"),
        root + QStringLiteral("/.JSDOS/dosbox.conf"),
    };
    for (const QString &c : candidates) if (QFileInfo::exists(c)) return c;
    return QString();
}

DisplayOptions optionsFor(const QString &identifier)
{
    DisplayOptions o = AppSettings::instance().globalDisplay();
    QFile f(AppPaths::overridesFile());
    if (!f.exists() || !f.open(QIODevice::ReadOnly)) return o;
    const QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();
    f.close();
    if (!root.contains(identifier)) return o;
    const QJsonObject ov = root.value(identifier).toObject();
    if (ov.contains(QStringLiteral("fullscreen"))) o.fullscreen = ov.value(QStringLiteral("fullscreen")).toBool();
    if (ov.contains(QStringLiteral("aspect"))) o.aspect = ov.value(QStringLiteral("aspect")).toBool();
    if (ov.contains(QStringLiteral("autolock"))) o.autolock = ov.value(QStringLiteral("autolock")).toBool();
    if (ov.contains(QStringLiteral("sound"))) o.sound = ov.value(QStringLiteral("sound")).toBool();
    if (ov.contains(QStringLiteral("cycles"))) o.cycles = ov.value(QStringLiteral("cycles")).toString();
    if (ov.contains(QStringLiteral("memsize"))) o.memsize = ov.value(QStringLiteral("memsize")).toInt();
    if (ov.contains(QStringLiteral("windowResolution"))) o.windowResolution = ov.value(QStringLiteral("windowResolution")).toString();
    return o;
}

static QJsonObject readOverrides()
{
    QFile f(AppPaths::overridesFile());
    if (!f.exists() || !f.open(QIODevice::ReadOnly)) return QJsonObject();
    const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
    f.close();
    return o;
}

static void writeOverrides(const QJsonObject &o)
{
    QDir().mkpath(AppPaths::dataDir());
    QFile f(AppPaths::overridesFile());
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        f.write(QJsonDocument(o).toJson(QJsonDocument::Indented));
        f.close();
    }
}

void saveOverride(const QString &identifier, const DisplayOptions &o)
{
    QJsonObject root = readOverrides();
    QJsonObject ov;
    ov.insert(QStringLiteral("fullscreen"), o.fullscreen);
    ov.insert(QStringLiteral("aspect"), o.aspect);
    ov.insert(QStringLiteral("autolock"), o.autolock);
    ov.insert(QStringLiteral("sound"), o.sound);
    ov.insert(QStringLiteral("cycles"), o.cycles);
    ov.insert(QStringLiteral("memsize"), o.memsize);
    ov.insert(QStringLiteral("windowResolution"), o.windowResolution);
    root.insert(identifier, ov);
    writeOverrides(root);
}

void clearOverride(const QString &identifier)
{
    QJsonObject root = readOverrides();
    if (root.contains(identifier)) {
        root.remove(identifier);
        writeOverrides(root);
    }
}

bool hasOverride(const QString &identifier)
{
    return readOverrides().contains(identifier);
}

QStringList defaultAutoexec(const Game &g, const InstalledGame &ig)
{
    const QString root = InstallStore::instance().gameRoot(ig.identifier);
    QStringList lines;
    lines << QStringLiteral("mount c %1").arg(quotePath(root));
    lines << QStringLiteral("c:");

    // CD image: prefer games.json "img" field, otherwise auto-detect iso/cue at root.
    QString imgFile;
    if (!g.img.isEmpty()) {
        const QString cand = resolveCaseInsensitive(root, g.img);
        if (QFileInfo::exists(cand)) imgFile = cand;
    }
    if (imgFile.isEmpty()) {
        const QDir d(root);
        for (const QString &name : d.entryList({QStringLiteral("*.iso"), QStringLiteral("*.cue"), QStringLiteral("*.ISO"), QStringLiteral("*.CUE")}, QDir::Files)) {
            imgFile = root + QLatin1Char('/') + name;
            break;
        }
    }
    if (!imgFile.isEmpty()) {
        lines << QStringLiteral("imgmount d %1 -t iso").arg(quotePath(imgFile));
    }
    // Floppy image: only when games.json says floppy a/b and an image exists at root.
    if (g.floppy == QStringLiteral("a") || g.floppy == QStringLiteral("b")) {
        const QDir d(root);
        for (const QString &name : d.entryList({QStringLiteral("*.img"), QStringLiteral("*.ima"), QStringLiteral("*.IMG"), QStringLiteral("*.IMA")}, QDir::Files)) {
            lines << QStringLiteral("imgmount %1 %2 -t floppy").arg(g.floppy, quotePath(root + QLatin1Char('/') + name));
            break;
        }
    }
    QString exe = ig.executable.isEmpty() ? g.executable : ig.executable;
    if (!exe.isEmpty()) lines << exe;
    lines << QStringLiteral("exit");
    return lines;
}

QStringList rewriteAutoexec(const QStringList &lines, const QString &gameRoot)
{
    QStringList out;
    for (const QString &raw : lines) {
        const QString t = raw.trimmed();
        if (t.isEmpty()) { out << raw; continue; }
        const QStringList tok = tokenizeLine(t);
        if (tok.isEmpty()) { out << raw; continue; }
        const QString cmd = tok.first().toLower();
        QStringList newTok = tok;
        if (cmd == QStringLiteral("mount") && tok.size() >= 3) {
            const QString p = tok.at(2);
            if (p == QStringLiteral(".") || p.startsWith(QStringLiteral("./")) || p.startsWith(QStringLiteral(".\\"))
                || !QDir::isAbsolutePath(p)) {
                newTok[2] = quotePath(resolveRelativeToken(p, gameRoot));
            }
        } else if (cmd == QStringLiteral("imgmount") && tok.size() >= 3) {
            for (int i = 2; i < newTok.size(); ++i) {
                QString s = newTok.at(i);
                if (s.startsWith('-') || s.startsWith('"')) continue;
                const QString low = s.toLower();
                if (low == QStringLiteral("iso") || low == QStringLiteral("cdrom") || low == QStringLiteral("floppy")
                    || low == QStringLiteral("fat") || low == QStringLiteral("hdd")) continue;
                // token right after "-t" is a type, skip it
                if (i >= 1 && tok.at(i - 1) == QStringLiteral("-t")) continue;
                newTok[i] = quotePath(resolveRelativeToken(s, gameRoot));
            }
        } else {
            for (int i = 0; i < newTok.size(); ++i) {
                const QString s = newTok.at(i);
                if (s.startsWith(QStringLiteral("./")) || s.startsWith(QStringLiteral(".\\"))) {
                    newTok[i] = quotePath(resolveRelativeToken(s, gameRoot));
                }
            }
        }
        QString joined;
        for (int i = 0; i < newTok.size(); ++i) {
            if (i) joined += QLatin1Char(' ');
            joined += newTok.at(i);
        }
        out << joined;
    }
    return out;
}

QString buildConf(const Game &g, const InstalledGame &ig, QString *err)
{
    const QString root = InstallStore::instance().gameRoot(ig.identifier);
    if (!QDir(root).exists()) {
        if (err) *err = QStringLiteral("游戏目录不存在：%1").arg(root);
        return QString();
    }

    ParsedConf conf = parseConf(QString::fromLatin1(kBaseConf));
    QStringList autoexecLines;
    bool hasBundleAutoexec = false;

    const QString bundlePath = bundleConfPath(g, ig);
    if (!bundlePath.isEmpty()) {
        QFile bf(bundlePath);
        if (bf.open(QIODevice::ReadOnly)) {
            const ParsedConf bundle = parseConf(QString::fromUtf8(bf.readAll()));
            bf.close();
            // Merge every bundle section except sdl/autoexec over the base defaults.
            for (const QString &sec : bundle.sectionOrder) {
                if (sec == QStringLiteral("sdl") || sec == QStringLiteral("autoexec")) continue;
                if (!conf.sections.contains(sec)) {
                    conf.sections.insert(sec, {});
                    conf.sectionOrder.append(sec);
                }
                for (const auto &kv : bundle.sections.value(sec))
                    setKey(conf, sec, kv.first, kv.second);
            }
            if (!bundle.autoexec.isEmpty()) {
                bool anyNonEmpty = false;
                for (const QString &l : bundle.autoexec) if (!l.trimmed().isEmpty()) { anyNonEmpty = true; break; }
                if (anyNonEmpty) {
                    autoexecLines = bundle.autoexec;
                    hasBundleAutoexec = true;
                }
            }
        }
    }

    const DisplayOptions opt = optionsFor(g.identifier);

    setKey(conf, QStringLiteral("sdl"), QStringLiteral("fullscreen"), opt.fullscreen ? QStringLiteral("true") : QStringLiteral("false"));
    setKey(conf, QStringLiteral("sdl"), QStringLiteral("autolock"), opt.autolock ? QStringLiteral("true") : QStringLiteral("false"));
    setKey(conf, QStringLiteral("sdl"), QStringLiteral("output"), QStringLiteral("default"));
    setKey(conf, QStringLiteral("sdl"), QStringLiteral("waitonerror"), QStringLiteral("false"));
    if (!opt.windowResolution.isEmpty())
        setKey(conf, QStringLiteral("sdl"), QStringLiteral("windowresolution"), opt.windowResolution);
    setKey(conf, QStringLiteral("render"), QStringLiteral("aspect"), opt.aspect ? QStringLiteral("true") : QStringLiteral("false"));
    setKey(conf, QStringLiteral("render"), QStringLiteral("scaler"), QStringLiteral("none"));
    setKey(conf, QStringLiteral("mixer"), QStringLiteral("nosound"), opt.sound ? QStringLiteral("false") : QStringLiteral("true"));
    if (!opt.cycles.trimmed().isEmpty())
        setKey(conf, QStringLiteral("cpu"), QStringLiteral("cycles"), opt.cycles.trimmed());
    if (opt.memsize > 0)
        setKey(conf, QStringLiteral("dosbox"), QStringLiteral("memsize"), QString::number(opt.memsize));
    setKey(conf, QStringLiteral("dosbox"), QStringLiteral("captures"), QDir::toNativeSeparators(root + QStringLiteral("/captures")));

    if (hasBundleAutoexec) {
        autoexecLines = rewriteAutoexec(autoexecLines, root);
        // Make sure DOSBox closes after the launched program exits.
        bool hasExit = false;
        for (const QString &l : autoexecLines) {
            if (l.trimmed().compare(QStringLiteral("exit"), Qt::CaseInsensitive) == 0) hasExit = true;
        }
        if (!hasExit) autoexecLines << QStringLiteral("exit");
    } else {
        autoexecLines = defaultAutoexec(g, ig);
    }

    QString out;
    out += QStringLiteral("# Generated by Chinese DOS Launcher for: %1\n").arg(g.identifier);
    out += QStringLiteral("# Source bundle config: %1\n\n").arg(bundlePath.isEmpty() ? QStringLiteral("(none)") : bundlePath);
    for (const QString &sec : conf.sectionOrder) {
        out += QLatin1Char('[') + sec + QStringLiteral("]\n");
        for (const auto &kv : conf.sections.value(sec))
            out += kv.first + QLatin1Char('=') + kv.second + QLatin1Char('\n');
        out += QLatin1Char('\n');
    }
    out += QStringLiteral("[autoexec]\n");
    for (const QString &l : autoexecLines) {
        out += l;
        out += QLatin1Char('\n');
    }
    return out;
}

bool writeConf(const Game &g, const InstalledGame &ig, QString *err)
{
    const QString text = buildConf(g, ig, err);
    if (text.isEmpty()) return false;
    QDir().mkpath(AppPaths::confDir());
    QFile f(confPath(g.identifier));
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (err) *err = QStringLiteral("无法写入配置：%1").arg(f.fileName());
        return false;
    }
    f.write(text.toUtf8());
    f.close();
    return true;
}

} // namespace ConfigGenerator
