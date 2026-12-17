#pragma once

#include "domain/AttributeChanges.h"
#include "domain/EntryProperties.h"
#include "infra/Checksum.h"
#include "domain/FileOperation.h"
#include "domain/ImageConversion.h"
#include "domain/Rename.h"

#include <QByteArray>
#include <QList>
#include <QObject>
#include <QStringList>

#include <functional>

namespace miaolan {
namespace services {
class OperationEngine;
}

namespace commands {

class WorkspaceController;

// 文件动作门面（命令层）：内部文件剪贴板（同时写入系统剪贴板）、拖放落点、
// 打开/打开方式、属性读取，以及操作队列的信号转发与控制（供 UI 进度/冲突对话框使用）。
class FileActions : public QObject
{
    Q_OBJECT

public:
    struct AppChoice {
        QString name;
        QString exec;
        QString icon;
        QString desktopId;
        QString note;
    };
    struct BurnDevice {
        QString device;
        QString model;
    };

    FileActions(services::OperationEngine *engine, WorkspaceController *workspace,
                QObject *parent = nullptr);

    // 内部剪贴板
    bool hasClipboard() const { return !m_paths.isEmpty(); }
    bool clipboardIsCut() const { return m_cut; }
    QStringList clipboardPaths() const { return m_paths; }
    void copySelection();
    void cutSelection();
    void copyPaths(const QStringList &paths);
    void cutPaths(const QStringList &paths);
    void clearClipboard();
    void pasteInto(const QString &destDir);

    // 拖放：copy=true 复制，false 移动。
    bool dropPaths(const QStringList &paths, const QString &destDir, bool copy);

    // 队列入口（供 UI 对话框调用）。
    void renamePath(const QString &path, const QString &newName);
    void trashPaths(const QStringList &paths);
    void deletePaths(const QStringList &paths);
    void createFolder(const QString &parentDir, const QString &name);
    void createFile(const QString &parentDir, const QString &name,
                    const QByteArray &content = QByteArray());
    // 新建文档：按类型写入最小有效模板（txt/md 文本，docx/xlsx/pptx 为 ZIP 容器）。
    enum class NewDocKind { Text = 0, Markdown = 1, Word = 2, Excel = 3, PowerPoint = 4 };
    void createDocument(const QString &parentDir, const QString &name, NewDocKind kind);
    static QString documentExtension(NewDocKind kind);
    static QString documentDefaultName(NewDocKind kind);

    // 压缩：在 destDir 生成唯一命名的压缩包（format: zip / 7z / tar.gz / tar），返回实际路径。
    static bool compress(const QStringList &paths, const QString &destDir, const QString &format,
                         QString *outputArchive, QString *error,
                         const std::function<void(qint64, qint64, const QString &)> &progress = {},
                         const std::function<bool()> &cancelled = {});
    // 带选项的压缩：level 为 0-9（-1 为默认），password 仅对 zip 生效。
    static bool compress(const QStringList &paths, const QString &destDir, const QString &format,
                         int level, const QString &password, QString *outputArchive,
                         QString *error,
                         const std::function<void(qint64, qint64, const QString &)> &progress = {},
                         const std::function<bool()> &cancelled = {});
    // 刻录/ISO 镜像：探测光驱与可用工具并调用外部刻录工具。
    static QList<BurnDevice> burnDevices();
    static QString isoBackend();
    static QString discBackend();
    static QString uniqueIsoPath(const QStringList &paths, const QString &destDir,
                                 const QString &label);
    static bool createIso(const QStringList &paths, const QString &isoPath, const QString &label,
                          QString *output, QString *error);
    static bool burnDisc(const QStringList &paths, const QString &device, const QString &label,
                         QString *output, QString *error);

    // 批量重命名：预览计划（纯计算）与提交执行。
    domain::RenamePlan previewBatchRename(const QStringList &names,
                                          const QStringList &existingNames,
                                          const domain::RenameRule &rule) const;
    void batchRename(const QStringList &paths, const QStringList &newNames);

    // 二次压缩包浏览/解压辅助（UI 判定用，不直接触碰 IO）。
    static bool isArchivePseudoPath(const QString &path);
    static bool isArchiveFilePath(const QString &path);
    static QString archiveFolderName(const QString &archivePath);
    static QString archiveParentDir(const QString &pseudoPath);
    bool isArchiveDirectory(const QString &pseudoPath) const;
    void extractArchive(const QString &archivePath, const QString &destDir,
                        const QString &subfolderName = QString());
    // 压缩包内原地编辑（事务回写，返回任务 id）。
    quint64 archiveCreateFolder(const QString &pseudoDir, const QString &name);
    quint64 archiveCreateFile(const QString &pseudoDir, const QString &name,
                              const QByteArray &content = QByteArray());
    quint64 archiveRename(const QString &pseudoPath, const QString &newName);
    quint64 archiveRemove(const QStringList &pseudoPaths);
    quint64 archiveImport(const QStringList &localPaths, const QString &pseudoDir);
    // 包内新建带模板内容的文档；导入系统剪贴板中的本地文件。
    quint64 archiveCreateDocument(const QString &pseudoDir, const QString &name, NewDocKind kind);
    quint64 archiveImportClipboard(const QString &pseudoDir);

    // 打开与属性
    bool openPath(const QString &path, QString *error) const;
    QList<AppChoice> applications() const;
    // 按系统 MIME 关联排序的打开方式候选：系统默认应用在最前，note 标注「系统默认」/「系统推荐」。
    QList<AppChoice> applicationsFor(const QString &path) const;
    bool openWith(const QString &path, const QString &exec, QString *error) const;
    // 在指定目录打开系统终端（platform::TerminalLauncher）。
    static bool openTerminal(const QString &directory, QString *error = nullptr);
    // 复制文本到系统剪贴板（每行一项）：完整路径 / 文件名 / 不含扩展名的名称 / 所在文件夹。
    static void copyPathsText(const QStringList &paths);
    static void copyNamesText(const QStringList &paths);
    static void copyBaseNamesText(const QStringList &paths);
    static void copyParentDirsText(const QStringList &paths);
    static domain::EntryProperties inspect(const QString &path);
    // 计算文件摘要（MD5/SHA1/SHA256），并比对同目录的 .md5/.sha1/.sha256 校验文件。
    static bool checksums(const QString &path, infra::ChecksumValues *out,
                          QVector<infra::SidecarCheck> *checks, QString *error);
    // 批量修改本地项目属性（权限/所有者/属组/修改时间）；压缩包内项目只读拒绝。
    static bool applyAttributes(const QStringList &paths, const domain::AttributeChanges &changes,
                                int *succeeded, int *failed, QString *firstError,
                                QString *error = nullptr);
    // 批量图片格式转换；压缩包内项目只读拒绝。
    static bool convertImages(const QStringList &paths, const domain::ImageConvertOptions &options,
                              int *succeeded, int *failed, QString *firstError,
                              QString *error = nullptr);

    // 操作队列（进度/冲突/撤销）
    bool isBusy() const;
    quint64 activeTaskId() const;
    QList<domain::OperationTaskInfo> taskQueue() const;
    bool canUndo() const;
    QString undoDescription() const;
    void undo();
    // 操作历史（查看与重试）。
    QList<domain::OperationRecord> operationHistory() const;
    quint64 retryOperation(int index);
    void clearOperationHistory();
    void pauseTask(quint64 taskId);
    void resumeTask(quint64 taskId);
    void cancelTask(quint64 taskId);
    void resolveConflict(quint64 taskId, domain::ConflictChoice choice, bool applyToAll);

signals:
    void taskStarted(quint64 taskId, const QString &description);
    void progressChanged(quint64 taskId, qint64 doneBytes, qint64 totalBytes,
                         const QString &currentFile);
    void pausedChanged(quint64 taskId, bool paused);
    void conflictDetected(quint64 taskId, const QString &sourcePath, const QString &targetPath);
    void taskFinished(quint64 taskId, bool success, bool cancelled, const QString &error);
    void queueChanged();
    void clipboardChanged();
    void undoStateChanged();
    void historyChanged();

private:
    void setClipboard(const QStringList &paths, bool cut);
    void syncSystemClipboard();
    QStringList externalClipboardPaths(bool *cut) const;
    QStringList cleaned(const QStringList &paths) const;

    services::OperationEngine *m_engine = nullptr;
    WorkspaceController *m_workspace = nullptr;
    QStringList m_paths;
    bool m_cut = false;
};

} // namespace commands
} // namespace miaolan
