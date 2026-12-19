#include "ui/dialogs/MetadataFilterDialog.h"

#include "commands/MetadataController.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLineEdit>
#include <QRadioButton>
#include <QVBoxLayout>
#include <QWidget>

namespace miaolan {
namespace ui {
namespace {

struct ColorItem {
    const char *key;
    const char *label;
};

} // namespace

MetadataFilterDialog::MetadataFilterDialog(bool starOnly, const QString &color,
                                           const QString &tag, QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("标注筛选"));

    m_all = new QRadioButton(tr("显示全部"), this);
    m_star = new QRadioButton(tr("仅显示带星标"), this);
    m_color = new QRadioButton(tr("仅显示指定颜色"), this);
    m_tag = new QRadioButton(tr("仅显示指定标签"), this);

    m_colorCombo = new QComboBox(this);
    const ColorItem colors[] = {
        {"red", QT_TRANSLATE_NOOP("MetadataFilterDialog", "红色")},
        {"orange", QT_TRANSLATE_NOOP("MetadataFilterDialog", "橙色")},
        {"yellow", QT_TRANSLATE_NOOP("MetadataFilterDialog", "黄色")},
        {"green", QT_TRANSLATE_NOOP("MetadataFilterDialog", "绿色")},
        {"blue", QT_TRANSLATE_NOOP("MetadataFilterDialog", "蓝色")},
        {"purple", QT_TRANSLATE_NOOP("MetadataFilterDialog", "紫色")},
    };
    for (const ColorItem &item : colors) {
        const QString key = QString::fromLatin1(item.key);
        m_colorCombo->addItem(tr(item.label), key);
    }
    const int colorIndex = m_colorCombo->findData(color);
    if (colorIndex >= 0) {
        m_colorCombo->setCurrentIndex(colorIndex);
    }
    m_tagEdit = new QLineEdit(tag, this);
    m_tagEdit->setPlaceholderText(tr("输入完整标签名"));

    auto *form = new QFormLayout();
    form->addRow(m_color, m_colorCombo);
    form->addRow(m_tag, m_tagEdit);

    if (starOnly) {
        m_star->setChecked(true);
    } else if (!color.isEmpty()) {
        m_color->setChecked(true);
    } else if (!tag.isEmpty()) {
        m_tag->setChecked(true);
    } else {
        m_all->setChecked(true);
    }

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto *layout = new QVBoxLayout(this);
    layout->addWidget(m_all);
    layout->addWidget(m_star);
    layout->addLayout(form);
    layout->addWidget(buttons);
    setLayout(layout);
}

bool MetadataFilterDialog::starOnly() const
{
    return m_star->isChecked();
}

QString MetadataFilterDialog::color() const
{
    return m_color->isChecked() ? m_colorCombo->currentData().toString() : QString();
}

QString MetadataFilterDialog::tag() const
{
    return m_tag->isChecked() ? m_tagEdit->text().trimmed() : QString();
}

} // namespace ui
} // namespace miaolan
