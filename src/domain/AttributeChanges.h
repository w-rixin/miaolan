#pragma once

#include <QString>
#include <QtGlobal>

namespace miaolan {
namespace domain {

// 批量属性修改请求：可同时修改权限位、所有者、属组与修改时间。
struct AttributeChanges {
    bool changeMode = false;
    quint32 mode = 0; // 权限位，仅允许 0000–7777（含特殊位）
    bool changeOwner = false;
    QString owner; // 用户名或数字 UID
    bool changeGroup = false;
    QString group; // 组名或数字 GID
    bool changeModified = false;
    qint64 modifiedSecs = 0; // 修改时间（Unix 秒）
};

// 校验并规范化请求：至少要有一项修改；名称去空白并限制长度与字符；权限位与时间范围合法。
bool normalizeAttributeChanges(const AttributeChanges &raw, AttributeChanges *normalized,
                               QString *error = nullptr);

} // namespace domain
} // namespace miaolan
