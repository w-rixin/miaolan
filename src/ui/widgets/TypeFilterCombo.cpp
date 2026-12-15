#include "ui/widgets/TypeFilterCombo.h"

#include "domain/SearchModels.h"

#include <QComboBox>
#include <QCoreApplication>
#include <QStringList>

namespace miaolan {
namespace ui {
namespace {

QString labelFor(const QString &category)
{
    if (category.isEmpty()) {
        return QCoreApplication::translate("TypeFilterCombo", "全部类型");
    }
    if (category == QStringLiteral("documents")) {
        return QCoreApplication::translate("TypeFilterCombo", "文档");
    }
    if (category == QStringLiteral("sheets")) {
        return QCoreApplication::translate("TypeFilterCombo", "表格");
    }
    if (category == QStringLiteral("slides")) {
        return QCoreApplication::translate("TypeFilterCombo", "演示");
    }
    if (category == QStringLiteral("images")) {
        return QCoreApplication::translate("TypeFilterCombo", "图片");
    }
    if (category == QStringLiteral("media")) {
        return QCoreApplication::translate("TypeFilterCombo", "音视频");
    }
    if (category == QStringLiteral("archives")) {
        return QCoreApplication::translate("TypeFilterCombo", "压缩包");
    }
    if (category == QStringLiteral("folders")) {
        return QCoreApplication::translate("TypeFilterCombo", "文件夹");
    }
    return QCoreApplication::translate("TypeFilterCombo", "其他");
}

} // namespace

void populateTypeFilterCombo(QComboBox *combo)
{
    if (!combo) {
        return;
    }
    combo->clear();
    combo->addItem(labelFor(QString()), QString());
    const QStringList categories = domain::searchTypeCategories();
    for (const QString &category : categories) {
        combo->addItem(labelFor(category), category);
    }
}

QString currentTypeFilter(const QComboBox *combo)
{
    return combo ? combo->currentData().toString() : QString();
}

} // namespace ui
} // namespace miaolan
