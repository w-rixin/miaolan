#include "ui/dialogs/RemoteDialog.h"

#include "commands/RemoteController.h"
#include "infra/FormatUtils.h"

#include <QAbstractItemView>
#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QList>
#include <QListWidget>
#include <QListWidgetItem>
#include <QPushButton>
#include <QSpinBox>
#include <QSplitter>
#include <QStringList>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QVBoxLayout>


namespace miaolan {
namespace ui {
namespace {

const char *const kConnectionIdRole = "connectionId";

} // namespace

RemoteDialog::RemoteDialog(commands::RemoteController *controller, const QString &localDir,
                           QWidget *parent)
    : QDialog(parent), m_controller(controller), m_localDir(localDir)
{
    setWindowTitle(tr("远程连接（FTP / FTPS / SFTP）"));
    resize(1080, 660);
    buildUi();
    connectSignals();
    reloadConnections();
    fillForm(nullptr);
    updateActions();
}

void RemoteDialog::buildUi()
{
    auto *root = new QVBoxLayout(this);

    auto *splitter = new QSplitter(Qt::Horizontal, this);
    splitter->setChildrenCollapsible(false);

    auto *left = new QWidget(splitter);
    auto *leftLayout = new QVBoxLayout(left);
    leftLayout->setContentsMargins(0, 0, 0, 0);
    leftLayout->addWidget(new QLabel(tr("连接配置"), left));

    m_connectionList = new QListWidget(left);
    m_connectionList->setMinimumWidth(220);
    leftLayout->addWidget(m_connectionList, 1);

    auto *connectionButtons = new QHBoxLayout();
    auto *newButton = new QPushButton(tr("新建"), left);
    m_saveButton = new QPushButton(tr("保存"), left);
    m_saveButton->setToolTip(tr("保存左侧表单为一条连接配置；密码单独加密保存"));
    m_deleteButton = new QPushButton(tr("删除"), left);
    connectionButtons->addWidget(newButton);
    connectionButtons->addWidget(m_saveButton);
    connectionButtons->addWidget(m_deleteButton);
    connectionButtons->addStretch(1);
    leftLayout->addLayout(connectionButtons);

    auto *form = new QFormLayout();
    m_nameEdit = new QLineEdit(left);
    m_nameEdit->setPlaceholderText(tr("例如：公司服务器"));
    form->addRow(tr("名称"), m_nameEdit);
    m_protocolCombo = new QComboBox(left);
    m_protocolCombo->addItem(QStringLiteral("FTP"),
                             static_cast<int>(domain::RemoteProtocol::Ftp));
    m_protocolCombo->addItem(QStringLiteral("FTPS（显式 TLS）"),
                             static_cast<int>(domain::RemoteProtocol::Ftps));
    m_protocolCombo->addItem(QStringLiteral("SFTP（SSH）"),
                             static_cast<int>(domain::RemoteProtocol::Sftp));
    m_protocolCombo->addItem(QStringLiteral("WebDAV（HTTP）"),
                             static_cast<int>(domain::RemoteProtocol::WebDav));
    m_protocolCombo->addItem(QStringLiteral("WebDAV（HTTPS）"),
                             static_cast<int>(domain::RemoteProtocol::WebDavs));
    form->addRow(tr("协议"), m_protocolCombo);
    m_hostEdit = new QLineEdit(left);
    m_hostEdit->setPlaceholderText(tr("主机名或 IP，可带端口，如 sftp://host:2222"));
    form->addRow(tr("主机"), m_hostEdit);
    m_portSpin = new QSpinBox(left);
    m_portSpin->setRange(0, 65535);
    m_portSpin->setSpecialValueText(tr("默认"));
    form->addRow(tr("端口"), m_portSpin);
    m_userEdit = new QLineEdit(left);
    form->addRow(tr("用户名"), m_userEdit);
    m_passwordEdit = new QLineEdit(left);
    m_passwordEdit->setEchoMode(QLineEdit::Password);
    form->addRow(tr("密码"), m_passwordEdit);
    m_rememberCheck = new QCheckBox(tr("记住密码（加密保存）"), left);
    m_rememberCheck->setChecked(true);
    form->addRow(QString(), m_rememberCheck);
    m_encodingCombo = new QComboBox(left);
    m_encodingCombo->addItem(QStringLiteral("UTF-8"), QStringLiteral("UTF-8"));
    m_encodingCombo->addItem(QStringLiteral("GB18030（GBK/GB2312）"), QStringLiteral("GB18030"));
    form->addRow(tr("列表编码"), m_encodingCombo);
    m_remotePathEdit = new QLineEdit(QStringLiteral("/"), left);
    m_remotePathEdit->setPlaceholderText(QStringLiteral("/"));
    form->addRow(tr("初始路径"), m_remotePathEdit);
    leftLayout->addLayout(form);
    leftLayout->addStretch(1);

    auto *right = new QWidget(splitter);
    auto *rightLayout = new QVBoxLayout(right);
    rightLayout->setContentsMargins(0, 0, 0, 0);
    auto *pathRow = new QHBoxLayout();
    pathRow->addWidget(new QLabel(tr("远程路径"), right));
    m_pathEdit = new QLineEdit(QStringLiteral("/"), right);
    m_pathEdit->setPlaceholderText(tr("输入路径后点「前往」，或双击列表中的目录进入"));
    pathRow->addWidget(m_pathEdit, 1);
    m_goButton = new QPushButton(tr("前往"), right);
    m_upButton = new QPushButton(tr("上级"), right);
    m_refreshButton = new QPushButton(tr("刷新"), right);
    pathRow->addWidget(m_goButton);
    pathRow->addWidget(m_upButton);
    pathRow->addWidget(m_refreshButton);
    rightLayout->addLayout(pathRow);

    auto *opRow = new QHBoxLayout();
    m_makeDirButton = new QPushButton(tr("新建文件夹"), right);
    m_renameButton = new QPushButton(tr("重命名"), right);
    m_deleteEntryButton = new QPushButton(tr("删除"), right);
    opRow->addWidget(m_makeDirButton);
    opRow->addWidget(m_renameButton);
    opRow->addWidget(m_deleteEntryButton);
    opRow->addStretch(1);
    rightLayout->addLayout(opRow);

    m_tree = new QTreeWidget(right);
    m_tree->setColumnCount(4);
    m_tree->setHeaderLabels(QStringList{tr("名称"), tr("大小"), tr("修改时间"), tr("类型")});
    m_tree->setRootIsDecorated(false);
    m_tree->setAlternatingRowColors(true);
    m_tree->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_tree->setUniformRowHeights(true);
    m_tree->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_tree->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_tree->header()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_tree->header()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    rightLayout->addWidget(m_tree, 1);

    auto *transferRow = new QHBoxLayout();
    auto *localLabel = new QLabel(tr("下载到：%1").arg(m_localDir), right);
    localLabel->setToolTip(m_localDir);
    transferRow->addWidget(localLabel, 1);
    m_downloadButton = new QPushButton(tr("下载选中文件"), right);
    m_uploadButton = new QPushButton(tr("上传文件…"), right);
    transferRow->addWidget(m_downloadButton);
    transferRow->addWidget(m_uploadButton);
    rightLayout->addLayout(transferRow);

    splitter->addWidget(left);
    splitter->addWidget(right);
    splitter->setStretchFactor(0, 0);
    splitter->setStretchFactor(1, 1);
    splitter->setSizes(QList<int>{360, 700});
    root->addWidget(splitter, 1);

    auto *footer = new QHBoxLayout();
    m_statusLabel = new QLabel(tr("就绪"), this);
    footer->addWidget(m_statusLabel, 1);
    auto *closeButton = new QPushButton(tr("关闭"), this);
    footer->addWidget(closeButton);
    root->addLayout(footer);

    connect(newButton, &QPushButton::clicked, this, &RemoteDialog::onNewConnection);
    connect(closeButton, &QPushButton::clicked, this, &QDialog::reject);
}

void RemoteDialog::connectSignals()
{
    connect(m_connectionList, &QListWidget::currentRowChanged, this,
            &RemoteDialog::onConnectionSelected);
    connect(m_saveButton, &QPushButton::clicked, this, &RemoteDialog::onSaveConnection);
    connect(m_deleteButton, &QPushButton::clicked, this, &RemoteDialog::onDeleteConnection);
    connect(m_goButton, &QPushButton::clicked, this, &RemoteDialog::onGo);
    connect(m_pathEdit, &QLineEdit::returnPressed, this, &RemoteDialog::onGo);
    connect(m_upButton, &QPushButton::clicked, this, &RemoteDialog::onUp);
    connect(m_refreshButton, &QPushButton::clicked, this, &RemoteDialog::onRefresh);
    connect(m_tree, &QTreeWidget::itemDoubleClicked, this, &RemoteDialog::onEntryActivated);
    connect(m_downloadButton, &QPushButton::clicked, this, &RemoteDialog::onDownload);
    connect(m_uploadButton, &QPushButton::clicked, this, &RemoteDialog::onUpload);
    connect(m_makeDirButton, &QPushButton::clicked, this, &RemoteDialog::onMakeDirectory);
    connect(m_renameButton, &QPushButton::clicked, this, &RemoteDialog::onRename);
    connect(m_deleteEntryButton, &QPushButton::clicked, this, &RemoteDialog::onDelete);
    connect(m_connectionList, &QListWidget::itemSelectionChanged, this,
            [this]() { updateActions(); });
    connect(m_tree, &QTreeWidget::itemSelectionChanged, this,
            [this]() { updateActions(); });
    if (!m_controller) {
        return;
    }
    connect(m_controller, &commands::RemoteController::connectionsChanged, this,
            [this]() { reloadConnections(selectedConnectionId()); });
    connect(m_controller, &commands::RemoteController::listFinished, this,
            &RemoteDialog::onListFinished);
    connect(m_controller, &commands::RemoteController::transferFinished, this,
            &RemoteDialog::onTransferFinished);
    connect(m_controller, &commands::RemoteController::busyChanged, this,
            &RemoteDialog::onBusyChanged);
}

} // namespace ui
} // namespace miaolan
