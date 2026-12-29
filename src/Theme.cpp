#include "Theme.h"

#include <QApplication>
#include <QCoreApplication>
#include <QEvent>
#include <QHash>
#include <QObject>
#include <QWidget>

#include <windows.h>
#include <dwmapi.h>

#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif
#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE_BEFORE_20H1
#define DWMWA_USE_IMMERSIVE_DARK_MODE_BEFORE_20H1 19
#endif

namespace {

Theme::Mode g_mode = Theme::Mode::Dark;
Theme::Notifier *g_notifier = nullptr;

class DarkTitleBarFilter : public QObject {
public:
    explicit DarkTitleBarFilter(QObject *parent) : QObject(parent) {}
protected:
    bool eventFilter(QObject *obj, QEvent *ev) override
    {
        if (ev->type() == QEvent::Show) {
            if (auto *w = qobject_cast<QWidget *>(obj)) {
                if (w->isWindow()) {
                    Theme::applyDarkTitleBar(w, Theme::currentMode() == Theme::Mode::Dark);
                }
            }
        }
        return QObject::eventFilter(obj, ev);
    }
};

/** @brief 将 QColor 转为 "#RRGGBB" 十六进制文本供 QSS 使用。 */
QString hex(const QColor &c)
{
    return c.name(QColor::HexRgb);
}

} // namespace

namespace Theme {

QString name(Mode m)
{
    return m == Mode::Light ? QStringLiteral("light") : QStringLiteral("dark");
}

Mode fromName(const QString &s)
{
    return s.compare(QStringLiteral("light"), Qt::CaseInsensitive) == 0 ? Mode::Light : Mode::Dark;
}

Mode currentMode()
{
    return g_mode;
}

void setCurrentMode(Mode m)
{
    if (g_mode == m) return;
    g_mode = m;
    if (g_notifier) emit g_notifier->changed();
}

Notifier *notifier()
{
    if (!g_notifier) {
        auto *app = qobject_cast<QApplication *>(QCoreApplication::instance());
        g_notifier = new Notifier(app ? static_cast<QObject *>(app) : nullptr);
    }
    return g_notifier;
}

void applyToApplication(QApplication *app, Mode m)
{
    if (!app) return;
    g_mode = m;
    app->setStyleSheet(styleSheet(m));
    refreshTitleBars();
    if (g_notifier) emit g_notifier->changed();
}

void applyDarkTitleBar(QWidget *widget, bool dark)
{
    if (!widget || !widget->isWindow()) return;
    const HWND hwnd = reinterpret_cast<HWND>(widget->winId());
    if (!hwnd) return;
    BOOL d = dark ? TRUE : FALSE;
    if (FAILED(DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &d, sizeof(d)))) {
        // Windows 10 1809-1909 used attribute 19.
        DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE_BEFORE_20H1, &d, sizeof(d));
    }
    // Force a non-client area repaint so the title bar updates immediately.
    const UINT flags = SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED | SWP_NOACTIVATE;
    SetWindowPos(hwnd, nullptr, 0, 0, 0, 0, flags);
}

void installDarkTitleBars(QObject *app)
{
    if (!app) return;
    app->installEventFilter(new DarkTitleBarFilter(app));
}

void refreshTitleBars()
{
    const bool dark = (g_mode == Mode::Dark);
    for (QWidget *w : QApplication::topLevelWidgets()) {
        if (w && w->isWindow() && w->isVisible()) applyDarkTitleBar(w, dark);
    }
}

Palette palette(Mode m)
{
    Palette p;
    if (m == Mode::Dark) {
        p.bg = QColor(0x14, 0x17, 0x1d);
        p.panel = QColor(0x1a, 0x1f, 0x28);
        p.sidebar = QColor(0x18, 0x1c, 0x24);
        p.card = QColor(0x1e, 0x24, 0x30);
        p.cardHover = QColor(0x26, 0x2e, 0x3d);
        p.cardUninstalled = QColor(0x18, 0x1c, 0x24);
        p.cardUninstalledHover = QColor(0x21, 0x27, 0x33);
        p.border = QColor(0x23, 0x2b, 0x38);
        p.borderHover = QColor(0x3d, 0x4b, 0x63);
        p.text = QColor(0xe6, 0xea, 0xf2);
        p.title = QColor(0xf2, 0xf5, 0xfa);
        p.muted = QColor(0x8a, 0x93, 0xa5);
        p.dim = QColor(0x6b, 0x74, 0x85);
        p.accent = QColor(0x4c, 0x8d, 0xff);
        p.success = QColor(0x2f, 0xc0, 0x6a);
        p.warning = QColor(0xf0, 0xa0, 0x30);
        p.coverDim = QColor(14, 16, 21, 168);
        p.coverGradient = QColor(0, 0, 0, 110);
        p.chipInstalledBg = QColor(0x1b, 0x5a, 0x36, 235);
        p.chipInstalledText = QColor(0x7d, 0xf0, 0xa8);
        p.chipUninstalledBg = QColor(0x2a, 0x31, 0x3f, 225);
        p.chipUninstalledText = QColor(0xa7, 0xb2, 0xc6);
        p.pinBadgeBg = QColor(0x3f, 0x7d, 0xf0, 235);
        p.pinBadgeText = QColor(Qt::white);
        p.typeChipBg = QColor(10, 12, 16, 170);
        p.typeChipText = QColor(0xdc, 0xe4, 0xf2);
        p.downloadOverlay = QColor(10, 12, 16, 150);
        p.progressTrack = QColor(0x2a, 0x33, 0x42);
        p.downloadText = QColor(Qt::white);
        p.titleUninstalled = QColor(0x93, 0x9d, 0xb0);
    } else {
        // Qt Creator "Light 2024" inspired palette, keeping the #4c8dff accent.
        p.bg = QColor(0xf8, 0xf9, 0xfa);
        p.panel = QColor(0xff, 0xff, 0xff);
        p.sidebar = QColor(0xf3, 0xf4, 0xf6);
        p.card = QColor(0xff, 0xff, 0xff);
        p.cardHover = QColor(0xf0, 0xf4, 0xfb);
        p.cardUninstalled = QColor(0xf3, 0xf4, 0xf6);
        p.cardUninstalledHover = QColor(0xe9, 0xec, 0xf1);
        p.border = QColor(0xe0, 0xe3, 0xe8);
        p.borderHover = QColor(0xc2, 0xcc, 0xd8);
        p.text = QColor(0x1f, 0x23, 0x28);
        p.title = QColor(0x14, 0x16, 0x1a);
        p.muted = QColor(0x5c, 0x63, 0x70);
        p.dim = QColor(0x8b, 0x94, 0xa3);
        p.accent = QColor(0x4c, 0x8d, 0xff);
        p.success = QColor(0x1f, 0x9d, 0x55);
        p.warning = QColor(0xd9, 0x82, 0x1a);
        p.coverDim = QColor(248, 249, 250, 160);
        p.coverGradient = QColor(0, 0, 0, 110);
        p.chipInstalledBg = QColor(0xd8, 0xf3, 0xe2, 235);
        p.chipInstalledText = QColor(0x14, 0x7a, 0x3f);
        p.chipUninstalledBg = QColor(0xe4, 0xe7, 0xec, 235);
        p.chipUninstalledText = QColor(0x55, 0x5f, 0x72);
        p.pinBadgeBg = QColor(0x3f, 0x7d, 0xf0, 235);
        p.pinBadgeText = QColor(Qt::white);
        p.typeChipBg = QColor(20, 24, 32, 175);
        p.typeChipText = QColor(0xf5, 0xf7, 0xfa);
        p.downloadOverlay = QColor(20, 24, 32, 160);
        p.progressTrack = QColor(0xd7, 0xdc, 0xe4);
        p.downloadText = QColor(Qt::white);
        p.titleUninstalled = QColor(0x8b, 0x94, 0xa3);
    }
    return p;
}

QString styleSheet(Mode m)
{
    const Palette p = palette(m);
    QHash<QString, QString> v;
    v[QStringLiteral("BG")] = hex(p.bg);
    v[QStringLiteral("TEXT")] = hex(p.text);
    v[QStringLiteral("TITLE")] = hex(p.title);
    v[QStringLiteral("MUTED")] = hex(p.muted);
    v[QStringLiteral("DIM")] = hex(p.dim);
    v[QStringLiteral("BORDER")] = hex(p.border);
    v[QStringLiteral("ACCENT")] = hex(p.accent);
    v[QStringLiteral("SIDEBAR")] = hex(p.sidebar);
    if (m == Mode::Dark) {
        v[QStringLiteral("DLGSTATUS")] = QStringLiteral("#cfd6e4");
        v[QStringLiteral("CHIPBG")] = QStringLiteral("#232b3a");
        v[QStringLiteral("CHIPTEXT")] = QStringLiteral("#b9c4d8");
        v[QStringLiteral("CHIPGREENBG")] = QStringLiteral("#163a26");
        v[QStringLiteral("CHIPGREENTEXT")] = QStringLiteral("#5fe08f");
        v[QStringLiteral("CHIPORANGEBG")] = QStringLiteral("#3d2c12");
        v[QStringLiteral("CHIPORANGETEXT")] = QStringLiteral("#f5b95c");
        v[QStringLiteral("INPUTBG")] = QStringLiteral("#1c222d");
        v[QStringLiteral("INPUTBORDER")] = QStringLiteral("#2c3646");
        v[QStringLiteral("SELECTBG")] = QStringLiteral("#2f5fbf");
        v[QStringLiteral("SELECTITEMBG")] = QStringLiteral("#2b3a55");
        v[QStringLiteral("BTNBG")] = QStringLiteral("#232b3a");
        v[QStringLiteral("BTNBORDER")] = QStringLiteral("#303b4e");
        v[QStringLiteral("BTNHOVER")] = QStringLiteral("#2b3547");
        v[QStringLiteral("BTNBORDERHOVER")] = QStringLiteral("#3d4b63");
        v[QStringLiteral("BTNPRESSED")] = QStringLiteral("#1d2532");
        v[QStringLiteral("DISABLEDTEXT")] = QStringLiteral("#5c6577");
        v[QStringLiteral("BTNDISABLED")] = QStringLiteral("#1b2029");
        v[QStringLiteral("BTNDISABLEDBORDER")] = QStringLiteral("#262e3c");
        v[QStringLiteral("PRIMARYBG")] = QStringLiteral("#3f7df0");
        v[QStringLiteral("PRIMARYPRESSED")] = QStringLiteral("#3369cc");
        v[QStringLiteral("DANGERBG")] = QStringLiteral("#3a1e22");
        v[QStringLiteral("DANGERBORDER")] = QStringLiteral("#5a2a30");
        v[QStringLiteral("DANGERTEXT")] = QStringLiteral("#ff8f8f");
        v[QStringLiteral("DANGERHOVER")] = QStringLiteral("#4a2329");
        v[QStringLiteral("ITEMHOVER")] = QStringLiteral("#222a38");
        v[QStringLiteral("ITEMSELECTED")] = QStringLiteral("#2b3a55");
        v[QStringLiteral("ITEMSELECTEDTEXT")] = QStringLiteral("#ffffff");
        v[QStringLiteral("ITEMDISABLED")] = QStringLiteral("#6f7a8f");
        v[QStringLiteral("SCROLLHANDLE")] = QStringLiteral("#2e3949");
        v[QStringLiteral("SCROLLHANDLEHOVER")] = QStringLiteral("#3d4b61");
        v[QStringLiteral("CHECKBORDER")] = QStringLiteral("#3a465a");
        v[QStringLiteral("TEXTBG")] = QStringLiteral("#171c25");
    } else {
        v[QStringLiteral("DLGSTATUS")] = QStringLiteral("#333942");
        v[QStringLiteral("CHIPBG")] = QStringLiteral("#eceff4");
        v[QStringLiteral("CHIPTEXT")] = QStringLiteral("#3c4452");
        v[QStringLiteral("CHIPGREENBG")] = QStringLiteral("#dff3e6");
        v[QStringLiteral("CHIPGREENTEXT")] = QStringLiteral("#1a7f45");
        v[QStringLiteral("CHIPORANGEBG")] = QStringLiteral("#fdf0d9");
        v[QStringLiteral("CHIPORANGETEXT")] = QStringLiteral("#a5640c");
        v[QStringLiteral("INPUTBG")] = QStringLiteral("#ffffff");
        v[QStringLiteral("INPUTBORDER")] = QStringLiteral("#d6dbe3");
        v[QStringLiteral("SELECTBG")] = QStringLiteral("#b9d3ff");
        v[QStringLiteral("SELECTITEMBG")] = QStringLiteral("#d9e5ff");
        v[QStringLiteral("BTNBG")] = QStringLiteral("#eef1f6");
        v[QStringLiteral("BTNBORDER")] = QStringLiteral("#d3d9e3");
        v[QStringLiteral("BTNHOVER")] = QStringLiteral("#e3e9f3");
        v[QStringLiteral("BTNBORDERHOVER")] = QStringLiteral("#b8c4d8");
        v[QStringLiteral("BTNPRESSED")] = QStringLiteral("#dbe2ee");
        v[QStringLiteral("DISABLEDTEXT")] = QStringLiteral("#a0a8b5");
        v[QStringLiteral("BTNDISABLED")] = QStringLiteral("#f2f4f7");
        v[QStringLiteral("BTNDISABLEDBORDER")] = QStringLiteral("#e6e9ef");
        v[QStringLiteral("PRIMARYBG")] = QStringLiteral("#3f7df0");
        v[QStringLiteral("PRIMARYPRESSED")] = QStringLiteral("#3369cc");
        v[QStringLiteral("DANGERBG")] = QStringLiteral("#fdeaea");
        v[QStringLiteral("DANGERBORDER")] = QStringLiteral("#f3c6c6");
        v[QStringLiteral("DANGERTEXT")] = QStringLiteral("#b4232c");
        v[QStringLiteral("DANGERHOVER")] = QStringLiteral("#f9d9d9");
        v[QStringLiteral("ITEMHOVER")] = QStringLiteral("#e7ebf2");
        v[QStringLiteral("ITEMSELECTED")] = QStringLiteral("#d9e5ff");
        v[QStringLiteral("ITEMSELECTEDTEXT")] = QStringLiteral("#1f2328");
        v[QStringLiteral("ITEMDISABLED")] = QStringLiteral("#9aa3b2");
        v[QStringLiteral("SCROLLHANDLE")] = QStringLiteral("#c8cfd9");
        v[QStringLiteral("SCROLLHANDLEHOVER")] = QStringLiteral("#aeb8c6");
        v[QStringLiteral("CHECKBORDER")] = QStringLiteral("#c4ccd8");
        v[QStringLiteral("TEXTBG")] = QStringLiteral("#ffffff");
    }

    QString qss = QStringLiteral(R"QSS(
* { font-family: "Microsoft YaHei UI", "Microsoft YaHei", "Segoe UI", sans-serif; font-size: 13px; }
QMainWindow, QDialog { background-color: @BG@; color: @TEXT@; }
QWidget { color: @TEXT@; }
QLabel { background: transparent; }
QLabel#titleLabel { font-size: 20px; font-weight: 700; color: @TITLE@; }
QLabel#subtitleLabel { color: @MUTED@; font-size: 12px; }
QLabel#sectionLabel { color: @MUTED@; font-size: 12px; font-weight: 600; padding: 8px 10px 4px 10px; }
QLabel#statusLabel { color: @MUTED@; font-size: 12px; }
QLabel#copyrightLabel { color: @DIM@; font-size: 11px; padding: 12px 6px 14px 6px; border-top: 1px solid @BORDER@; }
QLabel#dlgStatus { color: @DLGSTATUS@; font-size: 13px; }
QLabel#gameTitle { font-size: 20px; font-weight: 700; color: @TITLE@; }
QLabel#gameSubTitle { color: @MUTED@; font-size: 13px; }
QLabel#chipLabel { background: @CHIPBG@; color: @CHIPTEXT@; border-radius: 9px; padding: 2px 9px; font-size: 12px; }
QLabel#chipGreen { background: @CHIPGREENBG@; color: @CHIPGREENTEXT@; border-radius: 9px; padding: 2px 9px; font-size: 12px; }
QLabel#chipOrange { background: @CHIPORANGEBG@; color: @CHIPORANGETEXT@; border-radius: 9px; padding: 2px 9px; font-size: 12px; }
QLabel#hintLabel { color: @MUTED@; font-size: 12px; }

QLineEdit, QComboBox, QSpinBox, QPlainTextEdit, QTextEdit {
    background-color: @INPUTBG@; border: 1px solid @INPUTBORDER@; border-radius: 8px;
    padding: 6px 10px; color: @TEXT@; selection-background-color: @SELECTBG@;
}
QLineEdit:focus, QComboBox:focus, QSpinBox:focus, QPlainTextEdit:focus, QTextEdit:focus { border: 1px solid @ACCENT@; }
QLineEdit#searchBox { padding: 8px 12px; font-size: 13px; }
QComboBox::drop-down { border: none; width: 24px; }
QComboBox QAbstractItemView { background: @INPUTBG@; border: 1px solid @INPUTBORDER@; selection-background-color: @SELECTITEMBG@; outline: 0; }

QPushButton {
    background-color: @BTNBG@; border: 1px solid @BTNBORDER@; border-radius: 8px;
    padding: 7px 16px; color: @TEXT@; min-height: 18px;
}
QPushButton:hover { background-color: @BTNHOVER@; border-color: @BTNBORDERHOVER@; }
QPushButton:pressed { background-color: @BTNPRESSED@; }
QPushButton:disabled { color: @DISABLEDTEXT@; background-color: @BTNDISABLED@; border-color: @BTNDISABLEDBORDER@; }
QPushButton#primaryButton { background-color: @PRIMARYBG@; border: 1px solid @ACCENT@; color: white; font-weight: 600; }
QPushButton#primaryButton:hover { background-color: @ACCENT@; }
QPushButton#primaryButton:pressed { background-color: @PRIMARYPRESSED@; }
QPushButton#dangerButton { background-color: @DANGERBG@; border: 1px solid @DANGERBORDER@; color: @DANGERTEXT@; }
QPushButton#dangerButton:hover { background-color: @DANGERHOVER@; }
QPushButton#ghostButton { background-color: transparent; border: 1px solid @BTNBORDER@; }
QPushButton#ghostButton:hover { background-color: @BTNBG@; }
QToolButton { background-color: transparent; border: 1px solid transparent; border-radius: 8px; padding: 6px 10px; color: @DLGSTATUS@; }
QToolButton:hover { background-color: @BTNBG@; border-color: @BTNBORDER@; }

QListWidget { background-color: @BG@; border: none; outline: 0; }
QListWidget#sidebar { background-color: @SIDEBAR@; border: 1px solid @BORDER@; border-radius: 10px; padding: 6px; }
QListWidget#sidebar::item { padding: 7px 10px; border-radius: 6px; color: @CHIPTEXT@; }
QListWidget#sidebar::item:hover { background-color: @ITEMHOVER@; }
QListWidget#sidebar::item:selected { background-color: @ITEMSELECTED@; color: @ITEMSELECTEDTEXT@; }
QListWidget#sidebar::item:disabled { color: @ITEMDISABLED@; font-weight: 600; background: transparent; }

QScrollBar:vertical { background: transparent; width: 10px; margin: 2px; }
QScrollBar::handle:vertical { background: @SCROLLHANDLE@; border-radius: 4px; min-height: 30px; }
QScrollBar::handle:vertical:hover { background: @SCROLLHANDLEHOVER@; }
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: transparent; }
QScrollBar:horizontal { background: transparent; height: 10px; margin: 2px; }
QScrollBar::handle:horizontal { background: @SCROLLHANDLE@; border-radius: 4px; min-width: 30px; }
QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { width: 0; }

QProgressBar { background-color: @INPUTBG@; border: 1px solid @INPUTBORDER@; border-radius: 6px; text-align: center; color: @DLGSTATUS@; font-size: 11px; }
QProgressBar::chunk { background-color: @PRIMARYBG@; border-radius: 5px; }

QMenu { background-color: @INPUTBG@; border: 1px solid @INPUTBORDER@; padding: 5px; border-radius: 8px; }
QMenu::item { padding: 6px 22px 6px 14px; border-radius: 5px; }
QMenu::item:selected { background-color: @SELECTITEMBG@; }
QMenu::separator { height: 1px; background: @INPUTBORDER@; margin: 5px 8px; }

QCheckBox { spacing: 8px; }
QCheckBox::indicator { width: 16px; height: 16px; border-radius: 4px; border: 1px solid @CHECKBORDER@; background: @INPUTBG@; }
QCheckBox::indicator:checked { background: @PRIMARYBG@; border-color: @ACCENT@; }

QTextBrowser, QPlainTextEdit { background-color: @TEXTBG@; border: 1px solid @BORDER@; border-radius: 8px; padding: 10px; }
QGroupBox { border: 1px solid @BORDER@; border-radius: 10px; margin-top: 12px; padding: 12px 12px 10px 12px; font-weight: 600; color: @CHIPTEXT@; }
QGroupBox::title { subcontrol-origin: margin; left: 12px; padding: 0 6px; }
QStatusBar { background: @SIDEBAR@; color: @MUTED@; border-top: 1px solid @BORDER@; }
QToolTip { background-color: @BTNBG@; color: @TEXT@; border: 1px solid @CHECKBORDER@; padding: 4px 8px; }
)QSS");

    for (auto it = v.constBegin(); it != v.constEnd(); ++it) {
        qss.replace(QStringLiteral("@") + it.key() + QStringLiteral("@"), it.value());
    }
    return qss;
}

} // namespace Theme
