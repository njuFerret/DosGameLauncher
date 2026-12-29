#pragma once

#include <QDialog>
#include "Models.h"

class QLineEdit;
class QCheckBox;
class QComboBox;
class QSpinBox;
class QLabel;

/** @brief 设置对话框：路径、默认显示参数（双栏）、主题、DOSBox-X、元数据与导入操作。 */
class SettingsDialog : public QDialog {
    Q_OBJECT
public:
    explicit SettingsDialog(QWidget *parent = nullptr);

signals:
    void metadataRefreshed();  ///< 元数据刷新完成后发出

private slots:
    void save();                 ///< 保存所有设置写盘
    void browseGamesDir();       ///< 选择游戏目录
    void browseCacheDir();       ///< 选择缓存目录
    void browseShortcutsDir();   ///< 选择快捷方式目录
    void browseDosboxExe();      ///< 选择 DOSBox-X 可执行文件
    void downloadDosbox();       ///< 下载 DOSBox-X
    void refreshMetadata();      ///< 重新下载元数据
    void createAllShortcuts();   ///< 为所有已安装游戏创建快捷方式
    void importZipDir();         ///< 导入目录中的游戏 zip
    void updateDosboxStatus();   ///< 更新 DOSBox-X 状态标签

private:
    void load();                 ///< 从设置读取并填充控件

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
    int m_initialThemeIndex = 0; ///< 打开对话框时的主题索引，取消时用于回滚

public slots:
    void reject() override;      ///< 取消时回滚即时预览的主题
};
