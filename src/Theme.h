#pragma once
#include <QString>
#include <QColor>
#include <QObject>

class QApplication;
class QWidget;

namespace Theme {

// Theme identifier. "dark" is the original dark theme; "light" is the Qt Creator Light 2024 inspired theme.
enum class Mode { Dark, Light };

QString name(Mode m);
Mode fromName(const QString &s);          // defaults to Dark for unknown values
Mode currentMode();
void setCurrentMode(Mode m);              // stores current mode only (does not apply QSS)

// Notifier emitted whenever the active theme changes (for custom-painted widgets to refresh).
class Notifier : public QObject {
    Q_OBJECT
public:
    explicit Notifier(QObject *parent = nullptr) : QObject(parent) {}
signals:
    void changed();
};
Notifier *notifier();

// Apply stylesheet + title bar of the given mode to the whole application.
void applyToApplication(QApplication *app, Mode m);

// Applies the dark/light title bar (DWM immersive dark mode) to a native top-level window.
void applyDarkTitleBar(QWidget *widget, bool dark = true);
// Installs an application-wide event filter so every top-level window / dialog gets a matching title bar.
void installDarkTitleBars(QObject *app);
// Re-applies the title bar attribute to all existing top-level windows (after a theme switch).
void refreshTitleBars();

// Color palette for both QSS and custom-painted widgets (GameCardDelegate).
struct Palette {
    QColor bg, panel, sidebar, card, cardHover, cardUninstalled, cardUninstalledHover;
    QColor border, borderHover, text, title, muted, dim, accent, success, warning;
    QColor coverDim, coverGradient;
    QColor chipInstalledBg, chipInstalledText, chipUninstalledBg, chipUninstalledText;
    QColor pinBadgeBg, pinBadgeText;
    QColor typeChipBg, typeChipText;
    QColor downloadOverlay, progressTrack, downloadText;
    QColor titleUninstalled;
};
Palette palette(Mode m = currentMode());
inline Palette pal() { return palette(); }

// Convenience accessors to the active palette (kept for existing call sites).
inline QColor bg() { return pal().bg; }
inline QColor panel() { return pal().panel; }
inline QColor card() { return pal().card; }
inline QColor cardHover() { return pal().cardHover; }
inline QColor border() { return pal().border; }
inline QColor text() { return pal().text; }
inline QColor muted() { return pal().muted; }
inline QColor dim() { return pal().dim; }
inline QColor accent() { return pal().accent; }
inline QColor success() { return pal().success; }
inline QColor warning() { return pal().warning; }

QString styleSheet(Mode m = currentMode());

} // namespace Theme
