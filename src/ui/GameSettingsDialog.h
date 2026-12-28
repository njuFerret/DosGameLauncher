#pragma once

#include <QDialog>
#include "Models.h"

class QCheckBox;
class QComboBox;
class QSpinBox;

class GameSettingsDialog : public QDialog {
    Q_OBJECT
public:
    explicit GameSettingsDialog(const Game &game, QWidget *parent = nullptr);

private:
    void loadFrom(const DisplayOptions &o);
    void save();
    void resetToGlobal();

    Game m_game;
    QCheckBox *m_fullscreen = nullptr;
    QCheckBox *m_aspect = nullptr;
    QCheckBox *m_autolock = nullptr;
    QCheckBox *m_sound = nullptr;
    QComboBox *m_resolution = nullptr;
    QComboBox *m_cycles = nullptr;
    QSpinBox *m_memsize = nullptr;
};
