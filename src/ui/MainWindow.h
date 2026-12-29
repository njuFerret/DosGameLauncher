#pragma once

#include <QMainWindow>
#include <QVector>
#include <QHash>
#include "Models.h"

class QListWidget;
class QLineEdit;
class QComboBox;
class QLabel;
class QListWidgetItem;

/** @brief 主窗口：游戏网格、检索筛选、置顶/排序、右键操作与下载进度展示。 */
class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);

    /** @brief 确保元数据缓存可用（必要时弹出首次运行对话框）并加载全部数据。 */
    bool initialize();

public slots:
    /** @brief 启动指定游戏（供详情对话框等外部调用）。 */
    void launchGame(const QString &identifier);

private slots:
    void rebuildList();                                                       ///< 按筛选/排序重建游戏网格
    void onItemClicked(QListWidgetItem *item);                                ///< 单击卡片打开详情
    void onContextMenu(const QPoint &pos);                                    ///< 右键菜单（启动/置顶/快捷方式等）
    void openDetail(int gameIndex);                                           ///< 按可见下标打开详情对话框
    void openSettings();                                                      ///< 打开设置对话框
    void onDownloadProgress(const QString &id, qint64 recv, qint64 total);    ///< 更新卡片下载进度
    void onDownloadFinished(const QString &id, bool ok, const QString &error);///< 下载结束刷新卡片
    void onStoreChanged();                                                    ///< 安装状态变化刷新
    void onSidebarChanged();                                                  ///< 侧栏筛选条件变化刷新
    void updateCounts();                                                      ///< 更新侧栏各分类计数

private:
    void buildUi();                                                           ///< 搭建主界面布局
    void buildSidebar();                                                      ///< 搭建左侧筛选栏与版权声明
    void updateStatusBar();                                                   ///< 更新状态栏文本
    /** @brief 判断游戏是否匹配检索词（支持拼音首字母与多关键词）。 */
    bool matchesQuery(const struct Game &g, const QStringList &terms) const;

    QListWidget *m_grid = nullptr;       ///< 游戏网格
    QListWidget *m_statusList = nullptr; ///< 安装状态筛选
    QListWidget *m_typeList = nullptr;   ///< 游戏类型筛选
    QLineEdit *m_search = nullptr;       ///< 检索框
    QComboBox *m_sort = nullptr;         ///< 排序下拉
    QLabel *m_statusLabel = nullptr;     ///< 状态标签

    int m_statusFilter = 0;    ///< 0 全部，1 已安装，2 未安装
    QString m_typeFilter;      ///< 当前类型筛选
    QVector<int> m_visible;    ///< 当前可见的游戏下标（网格项 -> m_games 下标）
    bool m_hiddenForGame = false; ///< 启动游戏时是否临时隐藏主窗口
    bool m_rebuilding = false; ///< 防止重建列表时重入信号
};
