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

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);

    // Ensures metadata cache is available (first-run dialog) and loads everything.
    bool initialize();

public slots:
    void launchGame(const QString &identifier);

private slots:
    void rebuildList();
    void onItemClicked(QListWidgetItem *item);
    void onContextMenu(const QPoint &pos);
    void openDetail(int gameIndex);
    void openSettings();
    void onDownloadProgress(const QString &id, qint64 recv, qint64 total);
    void onDownloadFinished(const QString &id, bool ok, const QString &error);
    void onStoreChanged();
    void onSidebarChanged();
    void updateCounts();

private:
    void buildUi();
    void buildSidebar();
    void updateStatusBar();
    bool matchesQuery(const struct Game &g, const QStringList &terms) const;

    QListWidget *m_grid = nullptr;
    QListWidget *m_statusList = nullptr;
    QListWidget *m_typeList = nullptr;
    QLineEdit *m_search = nullptr;
    QComboBox *m_sort = nullptr;
    QLabel *m_statusLabel = nullptr;

    int m_statusFilter = 0;      // 0 all, 1 installed, 2 not installed
    QString m_typeFilter;
    QVector<int> m_visible;
    bool m_hiddenForGame = false;
    bool m_rebuilding = false;
};
