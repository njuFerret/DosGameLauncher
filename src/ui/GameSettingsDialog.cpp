#include "GameSettingsDialog.h"
#include "Theme.h"

#include "../AppPaths.h"
#include "../ConfigGenerator.h"
#include "../InstallStore.h"

#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

GameSettingsDialog::GameSettingsDialog(const Game &game, QWidget *parent)
    : QDialog(parent), m_game(game)
{
    setWindowTitle(QStringLiteral("游戏设置 - %1").arg(game.displayName()));
    setModal(true);
    setMinimumWidth(460);
    setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(22, 20, 22, 18);
    root->setSpacing(14);

    auto *hint = new QLabel(QStringLiteral("这里的修改只对《%1》生效；保存后会重新生成该游戏的 DOSBox-X 配置文件。").arg(game.displayName()), this);
    hint->setObjectName(QStringLiteral("hintLabel"));
    hint->setWordWrap(true);
    root->addWidget(hint);

    auto *form = new QFormLayout();
    form->setSpacing(10);
    form->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);

    m_fullscreen = new QCheckBox(QStringLiteral("启动时全屏"), this);
    form->addRow(QStringLiteral("显示模式"), m_fullscreen);

    m_resolution = new QComboBox(this);
    m_resolution->addItems({QStringLiteral("1024x768"), QStringLiteral("800x600"), QStringLiteral("1280x960"),
                            QStringLiteral("1600x1200"), QStringLiteral("original")});
    form->addRow(QStringLiteral("窗口分辨率"), m_resolution);

    m_aspect = new QCheckBox(QStringLiteral("保持 4:3 显示比例"), this);
    form->addRow(QStringLiteral("画面比例"), m_aspect);

    m_autolock = new QCheckBox(QStringLiteral("鼠标进入窗口时自动锁定"), this);
    form->addRow(QStringLiteral("鼠标"), m_autolock);

    m_sound = new QCheckBox(QStringLiteral("启用声音"), this);
    form->addRow(QStringLiteral("音效"), m_sound);

    m_cycles = new QComboBox(this);
    m_cycles->setEditable(true);
    m_cycles->addItems({QStringLiteral("auto"), QStringLiteral("max"), QStringLiteral("3000"),
                        QStringLiteral("10000"), QStringLiteral("20000"), QStringLiteral("30000"),
                        QStringLiteral("50000")});
    form->addRow(QStringLiteral("CPU 速度 (cycles)"), m_cycles);

    m_memsize = new QSpinBox(this);
    m_memsize->setRange(0, 128);
    m_memsize->setSingleStep(4);
    m_memsize->setSuffix(QStringLiteral(" MB"));
    m_memsize->setSpecialValueText(QStringLiteral("跟随游戏默认"));
    form->addRow(QStringLiteral("内存"), m_memsize);

    root->addLayout(form);

    auto *note = new QLabel(QStringLiteral("提示：按 Alt+Enter 可在游戏内随时切换全屏 / 窗口。"), this);
    note->setObjectName(QStringLiteral("hintLabel"));
    root->addWidget(note);

    auto *row = new QHBoxLayout();
    auto *btnReset = new QPushButton(QStringLiteral("恢复全局默认"), this);
    btnReset->setObjectName(QStringLiteral("ghostButton"));
    row->addWidget(btnReset);
    row->addStretch();
    auto *btnCancel = new QPushButton(QStringLiteral("取消"), this);
    auto *btnSave = new QPushButton(QStringLiteral("保存"), this);
    btnSave->setObjectName(QStringLiteral("primaryButton"));
    row->addWidget(btnCancel);
    row->addWidget(btnSave);
    root->addLayout(row);

    connect(btnReset, &QPushButton::clicked, this, &GameSettingsDialog::resetToGlobal);
    connect(btnCancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(btnSave, &QPushButton::clicked, this, &GameSettingsDialog::save);

    loadFrom(ConfigGenerator::optionsFor(game.identifier));
}

void GameSettingsDialog::loadFrom(const DisplayOptions &o)
{
    m_fullscreen->setChecked(o.fullscreen);
    m_aspect->setChecked(o.aspect);
    m_autolock->setChecked(o.autolock);
    m_sound->setChecked(o.sound);
    int idx = m_resolution->findText(o.windowResolution);
    if (idx < 0) { m_resolution->setEditable(true); m_resolution->setEditText(o.windowResolution); }
    else m_resolution->setCurrentIndex(idx);
    m_cycles->setEditText(o.cycles);
    m_memsize->setValue(o.memsize);
}

void GameSettingsDialog::resetToGlobal()
{
    ConfigGenerator::clearOverride(m_game.identifier);
    InstallStore::instance().setCustomConf(m_game.identifier, false);
    loadFrom(AppSettings::instance().globalDisplay());
}

void GameSettingsDialog::save()
{
    DisplayOptions o;
    o.fullscreen = m_fullscreen->isChecked();
    o.aspect = m_aspect->isChecked();
    o.autolock = m_autolock->isChecked();
    o.sound = m_sound->isChecked();
    o.windowResolution = m_resolution->currentText().trimmed();
    o.cycles = m_cycles->currentText().trimmed();
    if (o.cycles.isEmpty()) o.cycles = QStringLiteral("auto");
    o.memsize = m_memsize->value();

    ConfigGenerator::saveOverride(m_game.identifier, o);
    InstallStore::instance().setCustomConf(m_game.identifier, false);
    // Regenerate immediately so the conf reflects the new options.
    if (InstallStore::instance().isInstalled(m_game.identifier)) {
        ConfigGenerator::writeConf(m_game, InstallStore::instance().info(m_game.identifier));
    }
    accept();
}
