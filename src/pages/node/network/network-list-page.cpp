/**
 * @file          src/pages/node/network/network-list-page.cpp
 * @brief
 * @author        yuanxing <yuanxing@kylinsec.com>
 * @copyright (c) 2020 ~ 2025 KylinSec Co., Ltd.
 */

#include "network-list-page.h"
#include <kiran-log/qt5-log-i.h>
#include <kiran-titlebar-window.h>
#include <widget-property-helper.h>
#include <QApplication>
#include <QComboBox>
#include <QDesktopWidget>
#include <QLineEdit>
#include <QStandardItem>
#include "common/ip-mask-lineedit.h"
#include "message-dialog.h"
#include "notification-manager.h"

#define NAME "name"
#define REAL_IFS "parent"  // 物理网卡
#define IP_MASK "ip_mask"  // ip/掩码
#define GATEWAY "gateway"  // 网关

NetworkListPage::NetworkListPage(NetworkIfsType type, QWidget *parent) : TablePage(parent),
                                                                         m_type(type)
{
    m_objId = Network::generateId(this);

    if (m_type == NETWORK_IFS_TYPE_VIRT)
    {
        initButtons();
        initVirtIfsTable();
    }
    else if (m_type == NETWORK_IFS_TYPE_REAL)
    {
        initRealIfsTable();
    }

    initConnect();
}

void NetworkListPage::updateInfo(QString keyword)
{
    clearText();
    if (keyword.isEmpty())
    {
        Network::getInstance().listNetwork(m_objId, m_nodeId);
    }
}

void NetworkListPage::setNodeId(int64_t nodeId)
{
    m_nodeId = nodeId;
}

void NetworkListPage::onCreateVirtIfs()
{
    int bindable = 0;
    for (const QString &n : m_realIfs)
    {
        if (!n.endsWith(QLatin1String("-real")))
            ++bindable;
    }
    if (bindable <= 0)
    {
        MessageDialog::message(tr("Add virt interface"),
                               tr("No bindable physical network interface. Cannot create a virtual network interface."),
                               QString(),
                               ":/images/warning.svg",
                               MessageDialog::StandardButton::Ok);
        return;
    }
    showOperateDialog(OPERATE_TYPE_CREATE);
}

void NetworkListPage::onRemoveVirtIfs()
{
    auto ret = MessageDialog::message(tr("Delete virt interface"),
                                      tr("Are you sure to delete the virt interface?"),
                                      tr("It can't be recovered after deletion.Are you sure you want to continue?"),
                                      ":/images/warning.svg",
                                      MessageDialog::StandardButton::Yes | MessageDialog::StandardButton::Cancel);
    if (ret == MessageDialog::StandardButton::Yes)
    {
        auto itemInfo = getCheckedItemInfo(1).at(0);
        QString name = itemInfo[NAME].toString();
        Network::getInstance().removeNic(m_objId, m_nodeId, name.toStdString());
    }
}

void NetworkListPage::removeVirtIfs(int row)
{
    auto ret = MessageDialog::message(tr("Delete virt interface"),
                                      tr("Are you sure to delete the virt interface?"),
                                      tr("It can't be recovered after deletion.Are you sure you want to continue?"),
                                      ":/images/warning.svg",
                                      MessageDialog::StandardButton::Yes | MessageDialog::StandardButton::Cancel);
    if (ret == MessageDialog::StandardButton::Yes)
    {
        auto item = getItem(row, 1);
        auto infoMap = item->data().toMap();
        QString name = infoMap[NAME].toString();
        Network::getInstance().removeNic(m_objId, m_nodeId, name.toStdString());
    }
}

void NetworkListPage::onEditVirtIfs(int row)
{
    auto item = getItem(row, 1);
    auto infoMap = item->data().toMap();
    QString name = infoMap[NAME].toString();
    QString ipMask = infoMap[IP_MASK].toString();
    QString realIfs = infoMap[REAL_IFS].toString().isEmpty() ? tr("None(bridge)") : infoMap[REAL_IFS].toString();

    showOperateDialog(OPERATE_TYPE_EDIT, name, ipMask, realIfs);
}

void NetworkListPage::getListResult(const QString objId, const QPair<grpc::Status, network::ListReply> &reply)
{
    if (m_objId != objId)
        return;

    setOpBtnEnabled(OPERATOR_BUTTON_TYPE_BATCH, false);

    if (!reply.first.ok())
    {
        setOpBtnEnabled(OPERATOR_BUTTON_TYPE_SINGLE, false);
        KLOG_WARNING() << "Get network list result failed: " << reply.first.error_message().data();
        return;
    }

    clearTable();
    int row = 0;
    if (m_type == NETWORK_IFS_TYPE_REAL)
    {
        int size = reply.second.real_ifs().size();
        KLOG_DEBUG() << "Real ifs size: " << size;
        if (size <= 0)
        {
            setTableDefaultContent("-");
            return;
        }
        for (auto ifs : reply.second.real_ifs())
        {
            auto name = QString::fromStdString(ifs.name());
            auto ip = QString::fromStdString(ifs.ip_address());
            auto mask = QString::fromStdString(ifs.ip_mask());
            auto gateway = QString::fromStdString(ifs.gateway());
            auto mac = QString::fromStdString(ifs.mac_address());
            auto status = ifs.is_up();

            QStandardItem *checkItem = new QStandardItem();
            QStandardItem *nameItem = new QStandardItem(name);
            QStandardItem *ipItem = new QStandardItem(ip);
            QStandardItem *maskItem = new QStandardItem(mask);
            QStandardItem *gatewayItem = new QStandardItem(gateway);
            QStandardItem *macItem = new QStandardItem(mac);
            QStandardItem *statusItem = new QStandardItem(status == true ? tr("Up") : tr("Down"));

            KLOG_DEBUG() << "Get real ifs. "
                         << "name: " << name << "ip: " << ip;

            setTableItems(row, 0, QList<QStandardItem *>() << checkItem << nameItem << ipItem << maskItem << gatewayItem << macItem << statusItem);
            row++;
        }
    }
    else if (m_type == NETWORK_IFS_TYPE_VIRT)
    {
        setOpBtnEnabled(OPERATOR_BUTTON_TYPE_SINGLE, true);
        m_realIfs.clear();
        for (auto ifs : reply.second.real_ifs())
        {
            m_realIfs.append(QString::fromStdString(ifs.name()));
        }
        if (m_realIfs.isEmpty())
            KLOG_DEBUG() << "There is no real interface!";

        int size = reply.second.virtual_ifs().size();
        KLOG_DEBUG() << "Virture ifs size: " << size;

        if (size <= 0)
        {
            setTableDefaultContent("-");
            return;
        }

        setOpBtnEnabled(OPERATOR_BUTTON_TYPE_BATCH, true);
        QMap<QString, QVariant> infoMap;
        for (auto ifs : reply.second.virtual_ifs())
        {
            auto name = QString::fromStdString(ifs.name());
            auto ipMask = QString::fromStdString(ifs.ip_address() + "/" + std::to_string(ifs.ip_mask_len()));
            auto realName = QString::fromStdString(ifs.bind_real());
            auto gateway = QString::fromStdString(ifs.gateway());
            const bool isNvicParent = ifs.is_nvic_parent();

            infoMap.insert(NAME, name);
            infoMap.insert(REAL_IFS, realName);
            infoMap.insert(IP_MASK, ipMask);
            infoMap.insert(GATEWAY, gateway);
            infoMap.insert(HIDE_ACTIONS, isNvicParent);

            QStandardItem *checkItem = new QStandardItem();
            if (!isNvicParent)
                checkItem->setCheckable(true);
            QStandardItem *nameItem = new QStandardItem(name);
            nameItem->setData(QVariant::fromValue(infoMap));
            QStandardItem *ipMaskItem = new QStandardItem(ipMask);
            QStandardItem *realNameItem = new QStandardItem(realName);

            KLOG_DEBUG() << "Get virtual ifs. "
                         << "name: " << name << "ip/mask: " << ipMask;

            setTableItems(row, 0, QList<QStandardItem *>() << checkItem << nameItem << ipMaskItem << realNameItem);
            row++;
        }
    }
}

void NetworkListPage::getCreateResult(const QString objId, const QPair<grpc::Status, network::CreateNicReply> &reply)
{
    if (m_objId != objId)
        return;

    if (reply.first.ok())
    {
        NotificationManager::sendNotify(tr("Create virt interface successful!"), "");
        updateInfo();
        MessageDialog::message(tr("Add virt interface"),
                               tr("Operation succeeded!"),
                               tr("Create virt interface successful!"),
                               ":/images/success.svg",
                               MessageDialog::StandardButton::Ok);
    }
    else
        MessageDialog::message(tr("Add virt interface"),
                               tr("Create virt interface failed!"),
                               reply.first.error_message().data(),
                               ":/images/error.svg",
                               MessageDialog::StandardButton::Ok);
}

void NetworkListPage::getRemoveResult(const QString objId, const QPair<grpc::Status, network::RemoveNicReply> &reply)
{
    if (m_objId != objId)
        return;

    if (reply.first.ok())
    {
        updateInfo();
        MessageDialog::message(tr("Delete virt interface"),
                               tr("Operation succeeded!"),
                               tr("Remove virt interface successful!"),
                               ":/images/success.svg",
                               MessageDialog::StandardButton::Ok);
    }
    else
        MessageDialog::message(tr("Delete virt interface"),
                               tr("Remove virt interface failed!"),
                               reply.first.error_message().data(),
                               ":/images/error.svg",
                               MessageDialog::StandardButton::Ok);
}

void NetworkListPage::getUpdateResult(const QString objId, const QPair<grpc::Status, network::UpdateNicReply> &reply)
{
    if (m_objId != objId)
        return;

    if (reply.first.ok())
    {
        updateInfo();
        MessageDialog::message(tr("Edit virt interface"),
                               tr("Operation succeeded!"),
                               tr("Update virt interface successful!"),
                               ":/images/success.svg",
                               MessageDialog::StandardButton::Ok);
    }
    else
        MessageDialog::message(tr("Edit virt interface"),
                               tr("Update virt interface failed!"),
                               reply.first.error_message().data(),
                               ":/images/error.svg",
                               MessageDialog::StandardButton::Ok);
}

void NetworkListPage::initButtons()
{
    QPushButton *btnCreate = new QPushButton(this);
    btnCreate->setText(tr("Create"));
    btnCreate->setObjectName("btnCreate");
    btnCreate->setFixedSize(QSize(78, 32));
    addSingleOperationButton(btnCreate);
    connect(btnCreate, &QPushButton::clicked, this, &NetworkListPage::onCreateVirtIfs);

    QPushButton *btnRemove = new QPushButton(this);
    btnRemove->setText(tr("Remove"));
    btnRemove->setObjectName("btnRemove");
    btnRemove->setFixedSize(QSize(78, 32));
    connect(btnRemove, &QPushButton::clicked, this, &NetworkListPage::onRemoveVirtIfs);

    addBatchOperationButtons(QList<QPushButton *>() << btnRemove);
    setOpBtnEnabled(OPERATOR_BUTTON_TYPE_SINGLE, false);
    setOpBtnEnabled(OPERATOR_BUTTON_TYPE_BATCH, false);
}

void NetworkListPage::initConnect()
{
    if (m_type == NETWORK_IFS_TYPE_VIRT)
    {
        connect(&Network::getInstance(), &Network::createNicFinished, this, &NetworkListPage::getCreateResult);
        connect(&Network::getInstance(), &Network::removeNicFinished, this, &NetworkListPage::getRemoveResult);
        connect(&Network::getInstance(), &Network::updateNicFinished, this, &NetworkListPage::getUpdateResult);
    }
    connect(&Network::getInstance(), &Network::listNetworkFinished, this, &NetworkListPage::getListResult);
}

KiranTitlebarWindow *NetworkListPage::createOperateDialog(NetworkIfsOperateType type, QString name, QString ipMask, QString realIfs)
{
    KiranTitlebarWindow *window = new KiranTitlebarWindow(this);
    window->setAttribute(Qt::WA_DeleteOnClose, true);
    window->setWindowModality(Qt::ApplicationModal);
    type == OPERATE_TYPE_CREATE ? window->setTitle(tr("Add virt interface")) : window->setTitle(tr("Edit virt interface"));
    window->setIcon(QIcon(":/images/logo.png"));
    window->setButtonHints(KiranTitlebarWindow::TitlebarMinimizeButtonHint | KiranTitlebarWindow::TitlebarCloseButtonHint);
    window->setResizeable(false);

    // 创建内容窗口
    QWidget *content = new QWidget(window);
    QVBoxLayout *mainLayout = new QVBoxLayout(content);
    mainLayout->setSpacing(20);
    mainLayout->setContentsMargins(20, 20, 20, 20);

    QGridLayout *gridLayout = new QGridLayout;
    gridLayout->setMargin(0);
    gridLayout->setSpacing(10);

    QLabel *labName = new QLabel(QString("<font color=red>*</font>%1").arg(tr("Name:")), content);
    QLineEdit *lineEditName = new QLineEdit(content);
    // 与 Linux 网卡名长度一致（IFNAMSIZ-1）；创建时名称与所选物理网卡同步，由只读框展示
    lineEditName->setMaxLength(type == OPERATE_TYPE_CREATE ? 15 : 4);
    lineEditName->setValidator(new QRegularExpressionValidator(
        QRegularExpression(type == OPERATE_TYPE_CREATE ? "[a-zA-Z0-9._-]*" : "[a-zA-Z0-9]*"), lineEditName));
    lineEditName->setFixedHeight(36);
    if (type == OPERATE_TYPE_CREATE)
        lineEditName->setPlaceholderText(QString());
    else
        lineEditName->setPlaceholderText(tr("Please input 1-4 alphanumeric characters"));
    if (!name.isEmpty())
        lineEditName->setText(name);

    if (type == OPERATE_TYPE_EDIT)
        lineEditName->setDisabled(true);

    auto labIpMask = new QLabel(QString("<font color=red>*</font>%1").arg(tr("Ip/Mask:")), content);
    auto lineEditIpMask = new IpMaskLineEdit(content, true);
    lineEditIpMask->setFixedHeight(36);

    if (!ipMask.isEmpty())
    {
        KLOG_INFO() << "Set ip mask to ui:" << ipMask;
        lineEditIpMask->setIpMask(ipMask);
    }

    QLabel *labBindRealIfs = new QLabel(tr("Bind real interface:"), content);
    QComboBox *cbBindRealIfs = new QComboBox(content);
    cbBindRealIfs->setFixedHeight(36);
    QStringList realIfsList;
    for (const QString &n : m_realIfs)
    {
        if (!n.endsWith(QLatin1String("-real")))
            realIfsList.append(n);
    }
    if (type == OPERATE_TYPE_EDIT && !realIfs.isEmpty() && !realIfsList.contains(realIfs))
        realIfsList.append(realIfs);
    if (!realIfsList.isEmpty())
    {
        cbBindRealIfs->addItems(realIfsList);
        if (!realIfs.isEmpty())
            cbBindRealIfs->setCurrentText(realIfs);
    }

    if (type == OPERATE_TYPE_CREATE && !realIfsList.isEmpty())
    {
        lineEditName->setReadOnly(true);
        lineEditName->setText(cbBindRealIfs->currentText());
        connect(cbBindRealIfs, &QComboBox::currentTextChanged, lineEditName,
                [lineEditName](const QString &text) { lineEditName->setText(text); });
    }
    QLabel *labTip = new QLabel(content);
    labTip->setStyleSheet("color:#d30000");
    labTip->hide();

    gridLayout->addWidget(labName, 0, 0);
    gridLayout->addWidget(lineEditName, 0, 1);
    gridLayout->addWidget(labIpMask, 1, 0);
    gridLayout->addWidget(lineEditIpMask, 1, 1);
    gridLayout->addWidget(labBindRealIfs, 2, 0);
    gridLayout->addWidget(cbBindRealIfs, 2, 1);
    gridLayout->addWidget(labTip, 3, 1);

    QHBoxLayout *btnLayout = new QHBoxLayout;
    btnLayout->setMargin(0);
    btnLayout->setSpacing(20);

    QPushButton *btnConfirm = new QPushButton(tr("Confirm"), content);
    btnConfirm->setFixedSize(100, 40);
    Kiran::WidgetPropertyHelper::setButtonType(btnConfirm, Kiran::BUTTON_Default);
    connect(btnConfirm, &QPushButton::clicked,
            [=]
            {
                auto ipMask = lineEditIpMask->getIpMask();
                QString nameText = lineEditName->text().trimmed();
                if (nameText.isEmpty() || ipMask.isEmpty())
                {
                    labTip->setText(tr("Please input complete infomation!"));
                    labTip->show();
                    return;
                }

                // 创建时名称与物理网卡一致（Linux 网卡名规则）；编辑时沿用 1-4 位字母数字规则
                QRegularExpression nameRegex(type == OPERATE_TYPE_CREATE ? "^[-a-zA-Z0-9._]{1,15}$"
                                                                        : "^[a-zA-Z0-9]{1,4}$");
                if (!nameRegex.match(nameText).hasMatch())
                {
                    labTip->setText(type == OPERATE_TYPE_CREATE ? tr("Invalid network interface name.")
                                                                : tr("Please input 1-4 alphanumeric characters"));
                    labTip->show();
                    return;
                }

                else if (!lineEditIpMask->isValidIpMask(ipMask))
                {
                    KLOG_INFO() << "The input ip mask:" << ipMask << "is invalid.";
                    labTip->setText(tr("Please input correct ip/mask!"));
                    labTip->show();
                    return;
                }
                KLOG_INFO() << "Get ip mask from ui:" << ipMask;

                labTip->hide();
                if (type == OPERATE_TYPE_CREATE)
                {
                    network::CreateNicRequest req;
                    req.set_node_id(m_nodeId);
                    req.set_name(nameText.toStdString());
                    if (QString(tr("None(bridge)")) != cbBindRealIfs->currentText())
                    {
                        KLOG_DEBUG() << "Bind type: macvlan net";
                        req.set_parent(cbBindRealIfs->currentText().toStdString());
                    }
                    req.set_subnet(ipMask.toStdString());
                    Network::getInstance().createNic(m_objId, req);
                }
                else
                {
                    network::UpdateNicRequest req;
                    req.set_node_id(m_nodeId);
                    req.set_name(nameText.toStdString());
                    if (QString(tr("None(bridge)")) != cbBindRealIfs->currentText())
                    {
                        KLOG_DEBUG() << "Bind type: macvlan net";
                        req.set_parent(cbBindRealIfs->currentText().toStdString());
                    }

                    req.set_subnet(ipMask.toStdString());
                    Network::getInstance().updateNic(m_objId, req);
                }
                window->close();
            });

    QPushButton *btnCancel = new QPushButton(tr("Cancel"), content);
    btnCancel->setFixedSize(100, 40);
    connect(btnCancel, &QPushButton::clicked, window, &KiranTitlebarWindow::close);

    btnLayout->addStretch();
    btnLayout->addWidget(btnConfirm);
    btnLayout->addWidget(btnCancel);

    mainLayout->addLayout(gridLayout);
    mainLayout->addStretch();
    mainLayout->addLayout(btnLayout);

    window->setWindowContentWidget(content);
    window->resize(500, 400);

    return window;
}

void NetworkListPage::showOperateDialog(NetworkIfsOperateType type, QString name, QString ipMask, QString realIfs)
{
    auto window = createOperateDialog(type, name, ipMask, realIfs);
    if (!window)
    {
        return;
    }
    connect(window, &KiranTitlebarWindow::destroyed,
            [=]
            {
                window->deleteLater();
                // window = nullptr;
            });

    int screenNum = QApplication::desktop()->screenNumber(QCursor::pos());
    QRect screenGeometry = QApplication::desktop()->screenGeometry(screenNum);
    window->move(screenGeometry.x() + (screenGeometry.width() - window->width()) / 2,
                 screenGeometry.y() + (screenGeometry.height() - window->height()) / 2);
    window->raise();
    window->show();
}

void NetworkListPage::initRealIfsTable()
{
    QStringList tableHHeaderDate = {
        "",
        QString(tr("Network interface")),
        "IP",
        QString(tr("Mask")),
        QString(tr("Gateway")),
        "Mac",
        QString(tr("Status"))};
    setHeaderSections(tableHHeaderDate);
    setHeaderCheckable(false);
    setTableDefaultContent("-");
}

void NetworkListPage::initVirtIfsTable()
{
    QStringList tableHHeaderDate = {
        "",
        QString(tr("Network interface")),
        QString(tr("IP/Mask")),
        QString(tr("Real network interface")),
        QString(tr("Quick Actions"))};
    setHeaderSections(tableHHeaderDate);
    setHeaderCheckable(false);
    setTableDefaultContent("-");
    setTableSingleChoose(true);
    setTableActions(tableHHeaderDate.size() - 1, QMap<ACTION_BUTTON_TYPE, QPair<QString, QString>>{
                                                     {ACTION_BUTTON_TYPE_EDIT, QPair<QString, QString>{tr("Edit"), ":/images/edit.svg"}},
                                                     {ACTION_BUTTON_TYPE_DELETE, QPair<QString, QString>{tr("Delete"), ":/images/btn-delete-normal.png"}}});
    connect(this, &NetworkListPage::sigEdit, this, &NetworkListPage::onEditVirtIfs);
    connect(this, &NetworkListPage::sigDelete, this, &NetworkListPage::removeVirtIfs);
}
