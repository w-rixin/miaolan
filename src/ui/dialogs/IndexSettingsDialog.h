#pragma once

#include "domain/SearchModels.h"

#include <QDialog>
#include <QStringList>
#include <QVector>

class QCheckBox;
class QListWidget;
class QPlainTextEdit;
class QSpinBox;
class QVBoxLayout;

namespace miaolan {
namespace commands {
class QuickSearchController;
}
namespace ui {

// 索引设置对话框：配置索引根目录与排除规则，提供校验根目录 / 重新扫描 / 重建索引。
class IndexSettingsDialog : public QDialog
{
    Q_OBJECT

public:
    explicit IndexSettingsDialog(commands::QuickSearchController *controller,
                                 QWidget *parent = nullptr);

private slots:
    void addDirectory();
    void removeSelected();
    void resetExcludes();
    void validateRoots();
    void rebuildIndex();
    void rescanIndex();
    void acceptChanges();
    void addRemoteSource();
    void removeRemoteSource();
    void syncRemoteNow();

private:
    void buildRemoteSection(QVBoxLayout *root);
    void populateRemoteList();
    QStringList currentRoots() const;
    QStringList currentExcludes() const;
    QVector<domain::RemoteIndexSource> currentRemoteSources() const;
    bool applyConfig();

    commands::QuickSearchController *m_controller = nullptr;
    QListWidget *m_rootsList = nullptr;
    QPlainTextEdit *m_excludesEdit = nullptr;
    QListWidget *m_remoteList = nullptr;
    QCheckBox *m_contentCheck = nullptr;
    QSpinBox *m_remoteRefreshSpin = nullptr;
};

} // namespace ui
} // namespace miaolan
