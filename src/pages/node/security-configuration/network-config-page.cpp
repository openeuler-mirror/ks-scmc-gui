/**
 * @file          src/pages/node/security-configuration/network-access-ctl-page.cpp
 * @brief
 * @author        yuanxing <yuanxing@kylinsec.com>
 * @copyright (c) 2020 ~ 2025 KylinSec Co., Ltd.
 */

#include "network-config-page.h"
#include <kiran-log/qt5-log-i.h>
#include <widget-property-helper.h>
#include <QButtonGroup>
#include "common/message-dialog.h"
#include "common/notification-manager.h"
#include "common/security-widgets/network-access-list.h"
#include "common/security-widgets/security-list.h"
#include "ui_network-config-page.h"
NetworkConfigPage::NetworkConfigPage(QWidget* parent) : Page(parent),
                                                        ui(new Ui::NetworkConfigPage),
                                                        m_nodeID(-1),
                                                        m_accessCtrlEnabled(false),
                                                        m_whiteListEnabled(false),
                                                        m_accessList(nullptr),
                                                        m_processList(nullptr)
{
    ui->setupUi(this);
    m_objId = Node::generateId(this);
    initUI();
    initConnect();
}

NetworkConfigPage::~NetworkConfigPage()
{
    delete ui;
}

void NetworkConfigPage::updateInfo(QString keyword)
{
    m_accessList->clearItems();
    m_processList->clearItems();
    Node::getInstance().getNetworkRule(m_objId, m_nodeID);
    Node::getInstance().getNetworkProcessWhiteList(m_objId, m_nodeID);
}

void NetworkConfigPage::setNodeId(qint64 nodeID)
{
    m_nodeID = nodeID;
    getDefaultPorts();
}

void NetworkConfigPage::setConfigEnabled(int id)
{
    auto isEnable = m_btnMap[id];

    switch (id)
    {
    case BUTTON_TYPE_ACCESS_OPEN:
    case BUTTON_TYPE_ACCESS_CLOSE:
        m_accessList->setItemsEnable(isEnable);
        m_accessCtrlEnabled = isEnable;
        break;
    case BUTTON_TYPE_WHITE_LIST_OPEN:
    case BUTTON_TYPE_WHITE_LIST_CLOSE:
        m_processList->setItemsEnable(isEnable);
        m_whiteListEnabled = isEnable;
        break;
    default:
        break;
    }
}

void NetworkConfigPage::getNetworkRuleFinished(const QString objId, const QPair<grpc::Status, node::GetNetworkRuleReply>& reply)
{
    if (m_objId != objId)
        return;

    if (!reply.first.ok())
    {
        MessageDialog::showInformation(tr("Failed to get node network rules"),
                                       QString::fromStdString(reply.first.error_message()),
                                       QStringLiteral(":/images/error.svg"));
        KLOG_WARNING() << "Failed to get node:" << m_nodeID << "Network rule list:" << reply.first.error_message().data();
        return;
    }

    if (!reply.second.has_network_rule())
    {
        MessageDialog::showInformation(tr("Failed to get node network rules!"),
                                       tr("There is no network rules."),
                                       QStringLiteral(":/images/warning.svg"));
        KLOG_WARNING() << "Failed to get node:" << m_nodeID << "Network rule list:"
                       << "network_rule not found";
        return;
    }

    auto networkRule = reply.second.network_rule();
    bool isOn = networkRule.is_on();
    auto btn = isOn ? ui->btn_access_open : ui->btn_access_close;

    QList<NetworkAccessList::NetworkAccessInfo> infos;
    for (auto rule : networkRule.rules())
    {
        NetworkAccessList::NetworkAccessInfo info;

        QStringList protocols;
        for (std::string protocol : rule.protocols())
        {
            QString strProtocol = QString::fromStdString(protocol);
            if (0 == strProtocol.compare("tcp", Qt::CaseInsensitive) ||
                0 == strProtocol.compare("udp", Qt::CaseInsensitive) ||
                0 == strProtocol.compare("icmp", Qt::CaseInsensitive))

            {
                protocols.append(strProtocol);
            }
        }
        QString addr = QString::fromStdString(rule.addr().data());
        int port = rule.port();

        info.protocols = protocols;
        info.addr = addr;
        info.port = port;
        info.defaultPort = m_defaultPorts.contains(port);

        infos.append(info);
        KLOG_DEBUG() << "Get node:" << m_nodeID << "network rule from backend: "
                     << "enable:" << isOn << "rule:" << protocols << addr << port;
    }

    // 更新界面
    m_accessList->setNeteworkInfos(infos);
    btn->click();
}

void NetworkConfigPage::updateNetworkRuleFinished(const QString objId, const QPair<grpc::Status, node::UpdateNetworkRuleReply>& reply)
{
    if (m_objId != objId)
        return;

    if (!reply.first.ok())
    {
        MessageDialog::message(tr("Node network rules"),
                               tr("Failed to update node network rules"),
                               reply.first.error_message().data(),
                               ":/images/error.svg",
                               MessageDialog::StandardButton::Ok);
        KLOG_WARNING() << "Failed to update node:" << m_nodeID << "network rule:" << reply.first.error_message().data();
        return;
    }

    NotificationManager::sendNotify(tr("Successful to update node network rule!"), "");
}

void NetworkConfigPage::getNetworkProcessWhiteListFinished(const QString objId, const QPair<grpc::Status, node::GetNetworkProcessWhiteListReply>& reply)
{
    if (m_objId != objId)
        return;

    if (!reply.first.ok())
    {
        MessageDialog::showInformation(tr("Failed to get node network process white list"),
                                       QString::fromStdString(reply.first.error_message()),
                                       QStringLiteral(":/images/error.svg"));
        KLOG_WARNING() << "Failed to get node:" << m_nodeID << "Network process white list:" << reply.first.error_message().data();
        return;
    }

    if (!reply.second.has_nproc_protection())
    {
        MessageDialog::showInformation(tr("Failed to get node network process white list"),
                                       tr("There is no network process white list."),
                                       QStringLiteral(":/images/warning.svg"));
        KLOG_WARNING() << "Failed to get node:" << m_nodeID << "Network process white list:"
                       << "nproc_protection not found";
        return;
    }

    auto nprocProtection = reply.second.nproc_protection();
    auto isOn = nprocProtection.is_on();
    auto btn = isOn ? ui->btn_whitelist_open : ui->btn_whitelist_close;

    QStringList infos;
    for (auto rule : nprocProtection.exe_list())
    {
        infos.append(rule.data());
    }
    KLOG_DEBUG() << "Get node:" << m_nodeID << "network process white list from backend: "
                 << "enable:" << isOn << "procs:" << infos;

    // 更新界面
    m_processList->setSecurityInfos(infos);
    btn->click();
}

void NetworkConfigPage::updateNetworkProcessWhiteListFinished(const QString objId, const QPair<grpc::Status, node::UpdateNetworkProcessWhiteListReply>& reply)
{
    if (m_objId != objId)
        return;

    if (!reply.first.ok())
    {
        MessageDialog::message(tr("Node network process white list"),
                               tr("Failed to update node network process white list"),
                               reply.first.error_message().data(),
                               ":/images/error.svg",
                               MessageDialog::StandardButton::Ok);

        KLOG_WARNING() << "Failed to update node:" << m_nodeID << "network process white list:" << reply.first.error_message().data();
        return;
    }

    NotificationManager::sendNotify(tr("Successful to update node network process white list!"), "");
}

void NetworkConfigPage::save()
{
    saveNetworkRules();
    saveNetworkProcessWhiteList();
}

void NetworkConfigPage::initUI()
{
    Kiran::WidgetPropertyHelper::setButtonType(ui->btn_save, Kiran::BUTTON_Default);

    m_accessList = new NetworkAccessList(this);
    ui->layout_access_control->addWidget(m_accessList);

    m_processList = new SecurityList(tr("Network process"), tr("The process path error."), this);
    ui->layout_process->addWidget(m_processList);

    auto accessBtnGroup = new QButtonGroup(this);
    accessBtnGroup->addButton(ui->btn_access_close, BUTTON_TYPE_ACCESS_CLOSE);
    accessBtnGroup->addButton(ui->btn_access_open, BUTTON_TYPE_ACCESS_OPEN);

    auto whiteListBtnGroup = new QButtonGroup(this);
    whiteListBtnGroup->addButton(ui->btn_whitelist_open, BUTTON_TYPE_WHITE_LIST_OPEN);
    whiteListBtnGroup->addButton(ui->btn_whitelist_close, BUTTON_TYPE_WHITE_LIST_CLOSE);

    m_btnMap = {
        {BUTTON_TYPE_ACCESS_OPEN, true},
        {BUTTON_TYPE_ACCESS_CLOSE, false},
        {BUTTON_TYPE_WHITE_LIST_OPEN, true},
        {BUTTON_TYPE_WHITE_LIST_CLOSE, false},
    };

    connect(ui->btn_save, &QPushButton::clicked, this, &NetworkConfigPage::save);
    connect(accessBtnGroup, QOverload<int>::of(&QButtonGroup::buttonClicked), this, &NetworkConfigPage::setConfigEnabled);
    connect(whiteListBtnGroup, QOverload<int>::of(&QButtonGroup::buttonClicked), this, &NetworkConfigPage::setConfigEnabled);

    ui->btn_access_close->click();
    ui->btn_whitelist_close->click();
}

void NetworkConfigPage::initConnect()
{
    connect(&Node::getInstance(), &Node::getNetworkRuleFinished, this, &NetworkConfigPage::getNetworkRuleFinished);
    connect(&Node::getInstance(), &Node::updateNetworkRuleFinished, this, &NetworkConfigPage::updateNetworkRuleFinished);

    connect(&Node::getInstance(), &Node::getNetworkProcessWhiteListFinished, this, &NetworkConfigPage::getNetworkProcessWhiteListFinished);
    connect(&Node::getInstance(), &Node::updateNetworkProcessWhiteListFinished, this, &NetworkConfigPage::updateNetworkProcessWhiteListFinished);
}

void NetworkConfigPage::getDefaultPorts()
{
    auto reply = Node::getInstance().getNodeDefaultPort(m_nodeID);
    if (!reply.first.ok())
    {
        KLOG_WARNING() << "Failed to get node:" << m_nodeID << "default ports:" << reply.first.error_message().data();
        return;
    }

    auto blockedPorts = reply.second.blocked_ports();
    for (auto port : blockedPorts)
    {
        m_defaultPorts.append(port.port());
    }
    KLOG_DEBUG() << "Get node:" << m_nodeID << "default port from backend: " << m_defaultPorts;
}

void NetworkConfigPage::saveNetworkRules()
{
    if (m_accessCtrlEnabled && m_accessList->hasEmptyOrInvalidAccessIp())
    {
        MessageDialog::message(tr("Update Node Network Rules"),
                               tr("Input error"),
                               tr("Invalid address exists in the network address of network access control."),
                               ":/images/error.svg",
                               MessageDialog::StandardButton::Ok);
        return;
    }

    // 保存网络访问控制信息
    node::UpdateNetworkRuleRequest req;
    req.set_node_id(m_nodeID);

    auto securityCfg = req.mutable_security_config();

    auto networkRule = securityCfg->mutable_network_rule();
    networkRule->set_is_on(m_accessCtrlEnabled);

    auto infos = m_accessList->getNeteworkInfos();

    for (auto info : infos)
    {
        auto rules = networkRule->add_rules();
        foreach (auto protocol, info.protocols)
        {
            rules->add_protocols(protocol.toStdString());
        }
        rules->set_addr(info.addr.toStdString());

        if (m_defaultPorts.contains(info.port))
        {
            MessageDialog::message(tr("Update Node Network Rules"),
                                   tr("Failed to update node network rules"),
                                   tr("The port %1 is in use, please input again!").arg(info.port),
                                   ":/images/error.svg",
                                   MessageDialog::StandardButton::Yes);
            return;
        }
        else
        {
            rules->set_port(info.port);
        }

        KLOG_DEBUG() << "Set node:" << m_nodeID << "network rule to backend: "
                     << "enable:" << m_accessCtrlEnabled << "rule:" << info.protocols << info.addr << info.port;
    }

    Node::getInstance().updateNetworkRule(m_objId, req);
}

void NetworkConfigPage::saveNetworkProcessWhiteList()
{
    // 保存网络进程白名单信息
    node::UpdateNetworkProcessWhiteListRequest req;
    req.set_node_id(m_nodeID);

    auto securityCfg = req.mutable_security_config();

    auto nprocProtection = securityCfg->mutable_nproc_protection();
    nprocProtection->set_is_on(m_whiteListEnabled);

    QStringList procList;
    if (!m_processList->getSecurityInfos(procList))
    {
        MessageDialog::showInformation(tr("Failed to save the network process configuration"),
                                       tr("Please check the input parameters."),
                                       QStringLiteral(":/images/warning.svg"));
        return;
    }

    if (m_whiteListEnabled && procList.isEmpty())
    {
        MessageDialog::showInformation(tr("Failed to save the network process configuration"),
                                       tr("Please input the netword process white list when the network process white list is enabled."),
                                       QStringLiteral(":/images/warning.svg"));
        return;
    }

    for (auto proc : procList)
    {
        nprocProtection->add_exe_list(proc.toStdString());
    }

    KLOG_DEBUG() << "Set node:" << m_nodeID << "network process white list to backend: "
                 << "enable:" << m_whiteListEnabled << "procs:" << procList;
    Node::getInstance().updateNetworkProcessWhiteList(m_objId, req);
}
