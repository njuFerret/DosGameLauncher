#pragma once

#include <QDialog>
#include <QString>

class QLabel;
class QProgressBar;
class QPushButton;

// Generic modal progress dialog (used for DOSBox-X download, local import etc.).
class DownloadDialog : public QDialog {
    Q_OBJECT
public:
    explicit DownloadDialog(const QString &title, const QString &initialText, QWidget *parent = nullptr);

    void setStatus(const QString &text);
    void setProgress(qint64 received, qint64 total);
    void setIndeterminate(const QString &text);
    void allowClose(bool allow);
    void setCancelVisible(bool visible);
    bool wasCancelled() const { return m_cancelled; }

signals:
    void cancelRequested();

protected:
    void closeEvent(QCloseEvent *e) override;
    void reject() override;

private:
    QLabel *m_status = nullptr;
    QProgressBar *m_bar = nullptr;
    QPushButton *m_cancel = nullptr;
    bool m_cancelled = false;
    bool m_allowClose = false;
};
