#pragma once

#include <QWidget>

namespace miaolan {
namespace ui {

// 快速检索页占位（M4 接入秒索索引检索链路后替换为 QuickSearchPanel）。
class QuickSearchPlaceholder : public QWidget
{
    Q_OBJECT

public:
    explicit QuickSearchPlaceholder(QWidget *parent = nullptr);

signals:
    void backRequested();
};

} // namespace ui
} // namespace miaolan
