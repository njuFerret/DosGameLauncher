#include "DownloadDialog.h"

#include <QCloseEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QProgressBar>
#include <QPushButton>
#include <QVBoxLayout>

DownloadDialog::DownloadDialog(const QString &title, const QString &initialText, QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(title);
    setModal(true);
    setFixedWidth(460);
    setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);

    auto *lay = new QVBoxLayout(this);
    lay->setContentsMargins(22, 20, 22, 18);
    lay->setSpacing(14);

    m_status = new QLabel(initialText, this);
    m_status->setWordWrap(true);
    m_status->setObjectName(QStringLiteral("dlgStatus"));
    lay->addWidget(m_status);

    m_bar = new QProgressBar(this);
    m_bar->setRange(0, 100);
    m_bar->setValue(0);
    m_bar->setTextVisible(true);
    m_bar->setFixedHeight(18);
    lay->addWidget(m_bar);

    auto *row = new QHBoxLayout();
    row->addStretch();
    m_cancel = new QPushButton(QStringLiteral("取消"), this);
    m_cancel->setObjectName(QStringLiteral("ghostButton"));
    m_cancel->setMinimumWidth(84);
    row->addWidget(m_cancel);
    lay->addLayout(row);

    connect(m_cancel, &QPushButton::clicked, this, [this]() {
        m_cancelled = true;
        emit cancelRequested();
    });
}

void DownloadDialog::setStatus(const QString &text)
{
    m_status->setText(text);
}

void DownloadDialog::setProgress(qint64 received, qint64 total)
{
    if (total > 0) {
        m_bar->setRange(0, 1000);
        m_bar->setValue(int(qBound<qint64>(qint64(0), received * 1000 / total, qint64(1000))));
        m_bar->setFormat(QStringLiteral("%1 / %2 MB  (%3%)")
                             .arg(received / 1048576.0, 0, 'f', 1)
                             .arg(total / 1048576.0, 0, 'f', 1)
                             .arg(int(received * 100.0 / total)));
    } else {
        m_bar->setRange(0, 0);
        m_bar->setFormat(QStringLiteral("%1 MB").arg(received / 1048576.0, 0, 'f', 1));
    }
}

void DownloadDialog::setIndeterminate(const QString &text)
{
    m_status->setText(text);
    m_bar->setRange(0, 0);
    m_bar->setTextVisible(false);
}

void DownloadDialog::allowClose(bool allow)
{
    m_allowClose = allow;
    m_cancel->setVisible(!allow);
}

void DownloadDialog::setCancelVisible(bool visible)
{
    m_cancel->setVisible(visible);
}

void DownloadDialog::closeEvent(QCloseEvent *e)
{
    if (!m_allowClose) {
        e->ignore();
        return;
    }
    QDialog::closeEvent(e);
}

void DownloadDialog::reject()
{
    if (!m_allowClose) return;
    QDialog::reject();
}
