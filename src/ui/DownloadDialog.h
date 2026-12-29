#pragma once

#include <QDialog>
#include <QString>

class QLabel;
class QProgressBar;
class QPushButton;

/** @brief 通用模态进度对话框（DOSBox-X 下载、本地导入等场景复用）。 */
class DownloadDialog : public QDialog {
    Q_OBJECT
public:
    explicit DownloadDialog(const QString &title, const QString &initialText, QWidget *parent = nullptr);

    void setStatus(const QString &text);                  ///< 更新状态文本
    void setProgress(qint64 received, qint64 total);      ///< 更新进度条（不确定总量时转忙碌态）
    void setIndeterminate(const QString &text);           ///< 显示不确定进度并更新文本
    void allowClose(bool allow);                          ///< 允许/禁止关闭对话框
    void setCancelVisible(bool visible);                  ///< 显示/隐藏取消按钮
    bool wasCancelled() const { return m_cancelled; }     ///< 是否被用户取消

signals:
    void cancelRequested();  ///< 用户点击取消时发出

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
