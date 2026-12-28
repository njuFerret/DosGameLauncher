#include "ConfEditDialog.h"

#include "../AppPaths.h"
#include "../ConfigGenerator.h"
#include "../InstallStore.h"

#include <QDir>
#include <QFile>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>

ConfEditDialog::ConfEditDialog(const Game &game, QWidget *parent)
    : QDialog(parent), m_game(game)
{
    setWindowTitle(QStringLiteral("编辑 DOSBox-X 配置 - %1").arg(game.displayName()));
    setModal(true);
    resize(760, 600);
    setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(20, 18, 20, 16);
    root->setSpacing(12);

    auto *hint = new QLabel(QStringLiteral("配置文件路径：%1\n保存后将以自定义配置启动，不再自动覆盖；点击“恢复默认生成”可回到自动生成。")
                                .arg(AppPaths::displayPath(ConfigGenerator::confPath(game.identifier))), this);
    hint->setObjectName(QStringLiteral("hintLabel"));
    hint->setWordWrap(true);
    root->addWidget(hint);

    m_edit = new QPlainTextEdit(this);
    QFont mono(QStringLiteral("Consolas"));
    mono.setStyleHint(QFont::Monospace);
    mono.setPointSize(10);
    m_edit->setFont(mono);
    m_edit->setLineWrapMode(QPlainTextEdit::NoWrap);
    root->addWidget(m_edit, 1);

    const QString path = ConfigGenerator::confPath(game.identifier);
    const InstalledGame ig = InstallStore::instance().info(game.identifier);
    if (QFile::exists(path)) {
        QFile f(path);
        if (f.open(QIODevice::ReadOnly)) m_edit->setPlainText(QString::fromUtf8(f.readAll()));
    } else if (InstallStore::instance().isInstalled(game.identifier)) {
        m_edit->setPlainText(ConfigGenerator::buildConf(game, ig));
    }

    auto *row = new QHBoxLayout();
    auto *btnRestore = new QPushButton(QStringLiteral("恢复默认生成"), this);
    btnRestore->setObjectName(QStringLiteral("ghostButton"));
    row->addWidget(btnRestore);
    row->addStretch();
    auto *btnCancel = new QPushButton(QStringLiteral("取消"), this);
    auto *btnSave = new QPushButton(QStringLiteral("保存为自定义配置"), this);
    btnSave->setObjectName(QStringLiteral("primaryButton"));
    row->addWidget(btnCancel);
    row->addWidget(btnSave);
    root->addLayout(row);

    connect(btnRestore, &QPushButton::clicked, this, &ConfEditDialog::restoreDefault);
    connect(btnCancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(btnSave, &QPushButton::clicked, this, &ConfEditDialog::saveAsCustom);
}

void ConfEditDialog::saveAsCustom()
{
    const QString path = ConfigGenerator::confPath(m_game.identifier);
    QDir().mkpath(AppPaths::confDir());
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        QMessageBox::warning(this, QStringLiteral("保存失败"), QStringLiteral("无法写入：%1").arg(path));
        return;
    }
    f.write(m_edit->toPlainText().toUtf8());
    f.close();
    InstallStore::instance().setCustomConf(m_game.identifier, true);
    accept();
}

void ConfEditDialog::restoreDefault()
{
    const InstalledGame ig = InstallStore::instance().info(m_game.identifier);
    if (!InstallStore::instance().isInstalled(m_game.identifier)) {
        QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("请先安装游戏。"));
        return;
    }
    QString err;
    if (!ConfigGenerator::writeConf(m_game, ig, &err)) {
        QMessageBox::warning(this, QStringLiteral("失败"), err);
        return;
    }
    InstallStore::instance().setCustomConf(m_game.identifier, false);
    QFile f(ConfigGenerator::confPath(m_game.identifier));
    if (f.open(QIODevice::ReadOnly)) m_edit->setPlainText(QString::fromUtf8(f.readAll()));
    QMessageBox::information(this, QStringLiteral("已恢复"), QStringLiteral("已恢复为自动生成的默认配置。"));
}
