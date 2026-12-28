#pragma once

#include <QDialog>
#include "Models.h"

class QPlainTextEdit;

class ConfEditDialog : public QDialog {
    Q_OBJECT
public:
    explicit ConfEditDialog(const Game &game, QWidget *parent = nullptr);

private:
    void saveAsCustom();
    void restoreDefault();

    Game m_game;
    QPlainTextEdit *m_edit = nullptr;
};
