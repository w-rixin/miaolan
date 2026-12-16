#pragma once

#include "domain/RemoteModels.h"

#include <QDialog>
#include <QVector>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QSpinBox;
class QTreeWidget;
class QTreeWidgetItem;

namespace miaolan {
namespace commands {
class RemoteController;
}
namespace ui {

// 远程连接对话框：左侧管理 FTP/FTPS/SFTP 连接（密码加密保存），右侧浏览远程目录，
// 可把选中文件下载到本地当前目录，或上传本地文件到当前远程目录。
class RemoteDialog : public QDialog
{
    Q_OBJECT

public:
    RemoteDialog(commands::RemoteController *controller, const QString &localDir,
                 QWidget *parent = nullptr);

private slots:
    void onConnectionSelected(int row);
    void onNewConnection();
    void onSaveConnection();
    void onDeleteConnection();
    void onGo();
    void onUp();
    void onRefresh();
    void onEntryActivated(QTreeWidgetItem *item, int column);
    void onDownload();
    void onUpload();
    void onMakeDirectory();
    void onRename();
    void onDelete();
    void onListFinished(quint64 requestId, const QString &connectionId, const QString &remotePath,
                        const QVector<miaolan::domain::RemoteEntry> &entries, bool ok,
                        const QString &error);
    void onTransferFinished(quint64 requestId, const QString &connectionId,
                            const QString &message, bool ok, const QString &error);
    void onBusyChanged(bool busy);

private:
    void buildUi();
    void connectSignals();
    void reloadConnections(const QString &selectId = QString());
    void fillForm(const domain::RemoteConnection *connection);
    domain::RemoteConnection formConnection() const;
    void fillEntries(const QVector<domain::RemoteEntry> &entries);
    void updateActions();
    QString selectedConnectionId() const;
    QString browseConnectionId() const;
    void startList(const QString &connectionId, const QString &path);
    void setStatus(const QString &text);

    commands::RemoteController *m_controller = nullptr;
    QString m_localDir;
    QListWidget *m_connectionList = nullptr;
    QLineEdit *m_nameEdit = nullptr;
    QComboBox *m_protocolCombo = nullptr;
    QLineEdit *m_hostEdit = nullptr;
    QSpinBox *m_portSpin = nullptr;
    QLineEdit *m_userEdit = nullptr;
    QLineEdit *m_passwordEdit = nullptr;
    QCheckBox *m_rememberCheck = nullptr;
    QComboBox *m_encodingCombo = nullptr;
    QLineEdit *m_remotePathEdit = nullptr;
    QLineEdit *m_pathEdit = nullptr;
    QTreeWidget *m_tree = nullptr;
    QPushButton *m_goButton = nullptr;
    QPushButton *m_upButton = nullptr;
    QPushButton *m_refreshButton = nullptr;
    QPushButton *m_downloadButton = nullptr;
    QPushButton *m_uploadButton = nullptr;
    QPushButton *m_makeDirButton = nullptr;
    QPushButton *m_renameButton = nullptr;
    QPushButton *m_deleteEntryButton = nullptr;
    QPushButton *m_saveButton = nullptr;
    QPushButton *m_deleteButton = nullptr;
    QLabel *m_statusLabel = nullptr;
    QString m_activeConnectionId;
    QString m_currentPath;
    quint64 m_pendingListId = 0;
    quint64 m_pendingTransferId = 0;
    bool m_busy = false;
};

} // namespace ui
} // namespace miaolan
