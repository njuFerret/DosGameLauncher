#pragma once

#include <QDialog>
#include "Models.h"

class QCheckBox;
class QComboBox;
class QSpinBox;

/** @brief 单游戏显示选项覆盖对话框（写入 data/overrides.json）。 */
class GameSettingsDialog : public QDialog {
    Q_OBJECT
public:
    explicit GameSettingsDialog(const Game &game, QWidget *parent = nullptr);

private:
    void loadFrom(const DisplayOptions &o); ///< 用选项填充控件
    void save();                            ///< 保存覆盖项
    void resetToGlobal();                   ///< 清除覆盖，恢复全局默认

    Game m_game;
    QCheckBox *m_fullscreen = nullptr;
    QCheckBox *m_aspect = nullptr;
    QCheckBox *m_autolock = nullptr;
    QCheckBox *m_sound = nullptr;
    QComboBox *m_resolution = nullptr;
    QComboBox *m_cycles = nullptr;
    QSpinBox *m_memsize = nullptr;
};
