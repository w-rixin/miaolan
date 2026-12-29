#include "ui/MenuIcons.h"

#include <QHash>

namespace miaolan {
namespace ui {

QIcon MenuIcons::forCommand(const QString &commandId)
{
    // 用显式 insert 构建映射，规避 Qt 5.12 下初始化列表的类型推导歧义。
    static QHash<QString, QString> names;
    if (names.isEmpty()) {
        names.insert(QStringLiteral("file.open"), QStringLiteral("document-open"));
        names.insert(QStringLiteral("file.edit_text"), QStringLiteral("accessories-text-editor"));
        names.insert(QStringLiteral("file.open_with"), QStringLiteral("system-run"));
        names.insert(QStringLiteral("file.send_via_lanchat"), QStringLiteral("document-send"));
        names.insert(QStringLiteral("file.cut"), QStringLiteral("edit-cut"));
        names.insert(QStringLiteral("file.copy"), QStringLiteral("edit-copy"));
        names.insert(QStringLiteral("file.paste"), QStringLiteral("edit-paste"));
        names.insert(QStringLiteral("file.rename"), QStringLiteral("edit-rename"));
        names.insert(QStringLiteral("file.trash"), QStringLiteral("user-trash"));
        names.insert(QStringLiteral("file.delete"), QStringLiteral("edit-delete"));
        names.insert(QStringLiteral("file.properties"), QStringLiteral("document-properties"));
        names.insert(QStringLiteral("file.compress"), QStringLiteral("archive-insert"));
        names.insert(QStringLiteral("file.extract_here"), QStringLiteral("archive-extract"));
        names.insert(QStringLiteral("file.extract_to_folder"), QStringLiteral("archive-extract"));
        names.insert(QStringLiteral("file.archive_import"), QStringLiteral("archive-insert"));
        names.insert(QStringLiteral("file.burn"), QStringLiteral("media-optical"));
        names.insert(QStringLiteral("file.checksum"), QStringLiteral("document-verify"));
        names.insert(QStringLiteral("file.undo"), QStringLiteral("edit-undo"));
        names.insert(QStringLiteral("file.new_folder"), QStringLiteral("folder-new"));
        names.insert(QStringLiteral("file.new_text"), QStringLiteral("document-new"));
        names.insert(QStringLiteral("file.new_markdown"), QStringLiteral("document-new"));
        names.insert(QStringLiteral("file.new_docx"), QStringLiteral("document-new"));
        names.insert(QStringLiteral("file.new_xlsx"), QStringLiteral("document-new"));
        names.insert(QStringLiteral("file.new_pptx"), QStringLiteral("document-new"));
        names.insert(QStringLiteral("edit.select_all"), QStringLiteral("edit-select-all"));
        names.insert(QStringLiteral("edit.invert_selection"), QStringLiteral("edit-select-invert"));
        names.insert(QStringLiteral("edit.select_same_type"), QStringLiteral("edit-select-all"));
        names.insert(QStringLiteral("edit.copy_path"), QStringLiteral("edit-copy"));
        names.insert(QStringLiteral("edit.copy_name"), QStringLiteral("edit-copy"));
        names.insert(QStringLiteral("edit.copy_base_name"), QStringLiteral("edit-copy"));
        names.insert(QStringLiteral("edit.copy_dir_path"), QStringLiteral("edit-copy"));
        names.insert(QStringLiteral("tools.open_terminal"), QStringLiteral("utilities-terminal"));
        names.insert(QStringLiteral("nav.refresh"), QStringLiteral("view-refresh"));
        names.insert(QStringLiteral("nav.back"), QStringLiteral("go-previous"));
        names.insert(QStringLiteral("nav.forward"), QStringLiteral("go-next"));
        names.insert(QStringLiteral("nav.up"), QStringLiteral("go-up"));
        names.insert(QStringLiteral("nav.favorite"), QStringLiteral("starred"));
        names.insert(QStringLiteral("app.task_queue"), QStringLiteral("view-list-tree"));
        names.insert(QStringLiteral("app.operation_history"), QStringLiteral("document-recent"));
    }

    const QString name = names.value(commandId);
    if (name.isEmpty()) {
        return QIcon();
    }
    return QIcon::fromTheme(name);
}

} // namespace ui
} // miaolan
