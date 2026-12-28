#pragma once

#include <QDialog>
#include "Models.h"

class QLineEdit;
class QCheckBox;
class QComboBox;
class QSpinBox;
class QLabel;

class SettingsDialog : public QDialog {
    Q_OBJECT
public:
    explicit SettingsDialog(QWidget *parent = nullptr);

signals:
    void metadataRefreshed();

private slots:
    void save();
    void browseGamesDir();
    void browseCacheDir();
    void browseShortcutsDir();
    void browseDosboxExe();
    void downloadDosbox();
    void refreshMetadata();
    void createAllShortcuts();
    void importZipDir();
    void updateDosboxStatus();

private:
    void load();

    QLineEdit *m_gamesDir = nullptr;
    QLineEdit *m_cacheDir = nullptr;
    QLineEdit *m_shortcutsDir = nullptr;
    QLineEdit *m_dosboxPath = nullptr;
    QLabel *m_dosboxStatus = nullptr;

    QCheckBox *m_fullscreen = nullptr;
    QCheckBox *m_aspect = nullptr;
    QCheckBox *m_autolock = nullptr;
    QCheckBox *m_sound = nullptr;
    QComboBox *m_resolution = nullptr;
    QComboBox *m_cycles = nullptr;
    QSpinBox *m_memsize = nullptr;
    QCheckBox *m_keepZips = nullptr;

    QComboBox *m_themeCombo = nullptr;
    int m_initialThemeIndex = 0;   // for rollback when the dialog is cancelled

public slots:
    void reject() override;
};
