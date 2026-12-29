#pragma once

#include <QDialog>
#include "Models.h"

class QPlainTextEdit;

/** @brief DOSBox-X 配置文件编辑器：允许保存为自定义 conf 或恢复默认。 */
class ConfEditDialog : public QDialog {
    Q_OBJECT
public:
    explicit ConfEditDialog(const Game &game, QWidget *parent = nullptr);

private:
    void saveAsCustom();  ///< 保存编辑内容为自定义 conf 并置 customConf 标志
    void restoreDefault();///< 清除自定义 conf 标志，恢复自动生成

    Game m_game;
    QPlainTextEdit *m_edit = nullptr;
};
