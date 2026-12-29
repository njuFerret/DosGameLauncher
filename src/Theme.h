#pragma once
#include <QString>
#include <QColor>
#include <QObject>

class QApplication;
class QWidget;

/** @brief 双主题（dark / light）管理：调色板、QSS 与 DWM 标题栏。 */
namespace Theme {

/** @brief 主题枚举。dark 为原有暗色主题；light 为仿 Qt Creator Light 2024 的浅色主题。 */
enum class Mode { Dark, Light };

QString name(Mode m);                  ///< 主题枚举转配置名（"dark" / "light"）
Mode fromName(const QString &s);       ///< 配置名转主题枚举，未知值默认 Dark
Mode currentMode();                    ///< 获取当前主题
void setCurrentMode(Mode m);           ///< 仅记录当前主题（不应用 QSS）

/** @brief 主题切换通知器，供自绘控件刷新。 */
class Notifier : public QObject {
    Q_OBJECT
public:
    explicit Notifier(QObject *parent = nullptr) : QObject(parent) {}
signals:
    void changed();  ///< 活动主题变化时发出
};
/** @brief 获取全局通知器实例。 */
Notifier *notifier();

/** @brief 将指定主题的 QSS 与标题栏应用到整个应用程序。 */
void applyToApplication(QApplication *app, Mode m);

/** @brief 对顶层原生窗口应用深/浅色标题栏（DWM immersive dark mode）。 */
void applyDarkTitleBar(QWidget *widget, bool dark = true);
/** @brief 安装应用级事件过滤器，使每个顶层窗口/对话框获得匹配的标题栏。 */
void installDarkTitleBars(QObject *app);
/** @brief 主题切换后重刷所有现有顶层窗口的标题栏属性。 */
void refreshTitleBars();

/** @brief 双主题共用调色板，供 QSS 与自绘委托（GameCardDelegate）取色。 */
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
Palette palette(Mode m = currentMode()); ///< 获取指定主题的调色板
inline Palette pal() { return palette(); } ///< 便捷获取当前主题调色板

/** @brief 当前调色板各常用色的便捷访问器（兼容既有调用点）。 */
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

/** @brief 生成指定主题的 QSS 样式表。 */
QString styleSheet(Mode m = currentMode());

} // namespace Theme
