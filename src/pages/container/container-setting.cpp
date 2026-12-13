/**
 * @file          /ks-scmc-gui/src/pages/container/container-setting.cpp
 * @brief
 * @author        yuanxing <yuanxing@kylinos.com>
 * @copyright (c) 2022 KylinSec. All rights reserved.
 */
#include "container-setting.h"
#include <kiran-log/qt5-log-i.h>
#include <QComboBox>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPair>
#include "advanced-configuration/cmd-conf-tab.h"
#include "advanced-configuration/envs-conf-tab.h"
#include "advanced-configuration/high-availability-tab.h"
#include "advanced-configuration/ipc-tab.h"
#include "advanced-configuration/volumes-conf-tab.h"
#include "base-configuration/cpu-conf-tab.h"
#include "base-configuration/disk-conf-tab.h"
#include "base-configuration/memory-conf-tab.h"
#include "base-configuration/network-conf-tab.h"
#include "common/authorization-dialog.h"
#include "common/guide-item.h"
#include "common/message-dialog.h"
#include "def.h"
#include "notification-manager.h"
#include "security-configuration/network-access-ctl-tab.h"
#include "security-configuration/security-level-tab.h"
#include "security-configuration/security-list-tab.h"
#include "security-configuration/start-stop-control-tab.h"
#include "ui_container-setting.h"

#define CPU "CPU"
#define MEMORY QObject::tr("Memory")
#define NETWORK_CARD QObject::tr("Network card")
#define DISK QObject::tr("Disk")
#define CMD QObject::tr("Startup paramenters")
#define ENVS QObject::tr("ENVS")
#define VOLUMES QObject::tr("Volumes")
#define HIGH_AVAILABILITY QObject::tr("High availability")
#define IPC QObject::tr("IPC")
#define FILE_PROTECT QObject::tr("File protect")
#define PROCESS_SECURITY QObject::tr("Process security")
#define NETWORK_ACCESS_CONTROL QObject::tr("Network access control")
#define NETWORK_PROCESS_WHITE_LIST QObject::tr("Network process white list")
#define SECURITY_LEVEL_CONFIGURATION QObject ::tr("Security Level Configuration")
#define START_STOP_CONTROL QObject::tr("Start stop control")

const std::string TagContainerDescription = "TAG_CONTAINER_DESC";

#define SETTINGS_FORMAT_CONFIG_DIR "/etc/ks-scmc-gui/"
#define SETTINGS_FORMAT_CONFIG_FILENAME "container-setting.conf"
#define SETTINGS_FORMAT_GROUP_ENV "environment"
#define SETTINGS_FORMAT_GROUP_VOLUMES "volumes"
#define SETTINGS_FORMAT_KEY_AVAILABLE "Editable"

ContainerSetting::ContainerSetting(ContainerSettingType type, QWidget *parent) : QWidget(parent),
                                                                                 ui(new Ui::ContainerSetting),
                                                                                 m_settings(nullptr),
                                                                                 m_baseConfStack(nullptr),
                                                                                 m_advancedConfStack(nullptr),
                                                                                 m_securityConfStack(nullptr),
                                                                                 m_addMenu(nullptr),
                                                                                 m_templateId(-1),
                                                                                 m_netWorkCount(0),
                                                                                 m_diskCount(0),
                                                                                 m_type(type),
                                                                                 m_envEditable(true),
                                                                                 m_volumesEditable(true)

{
    ui->setupUi(this);
    m_objId = Container::generateId(this);

    auto fileName = QString("%1%2").arg(SETTINGS_FORMAT_CONFIG_DIR).arg(SETTINGS_FORMAT_CONFIG_FILENAME);
    m_settings = new QSettings(fileName, QSettings::IniFormat, this);

    initUI();
    initConnection();
    loadSettings();
}

static bool isOfflineContainerStatus(const QString &status)
{
    auto s = status.trimmed().toLower();
    return (s == "created" || s == "exited" || s == "dead");
}

ContainerSetting::~ContainerSetting()
{
    delete ui;
    m_netWorkPages.clear();
    m_advancedItems.clear();
    m_baseItems.clear();
}

void ContainerSetting::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    QStyleOption opt;
    opt.init(this);
    QPainter p(this);
    style()->drawPrimitive(QStyle::PE_Widget, &opt, &p, this);
    QWidget::paintEvent(event);
}

void ContainerSetting::setItems(int row, int col, QWidget *item)
{
    ui->gridLayout->addWidget(item, row, col);
}

void ContainerSetting::setTemplateList(QMultiMap<int, QPair<int, QString>> templateMap)
{
    m_templateMap = templateMap;
    auto iter = templateMap.begin();
    while (iter != templateMap.end())
    {
        qint64 templateId = iter.key();
        QPair<int, QString> templateInfo = iter.value();
        QString templateName = templateInfo.second;
        ui->cb_template->addItem(templateName, templateId);
        iter++;
    }
}

void ContainerSetting::setNodeInfos(QMap<int, NodeInfo *> nodeInfoMap)
{
    m_nodeInfoMap = nodeInfoMap;
    m_nodeTotalCPU.clear();
    m_nodeTotalMemory.clear();
    ui->cb_node->blockSignals(true);
    ui->cb_node->clear();
    auto iter = nodeInfoMap.begin();
    while (iter != nodeInfoMap.end())
    {
        auto nodeId = iter.key();
        auto nodeInfo = iter.value();
        m_nodeTotalCPU.insert(nodeId, nodeInfo->totalCPU);
        m_nodeTotalMemory.insert(nodeId, nodeInfo->totalMemory);
        // 插入cpu、内存总数后再将节点插入到下拉框，这样切换节点时槽函数中才会有对应数据
        ui->cb_node->addItem(nodeInfo->nodeAddr, nodeId);
        iter++;
    }
    ui->cb_node->blockSignals(false);

    if (shouldRefreshImageOnNodeChange())
    {
        refreshImageListForCurrentNode();
    }
}

void ContainerSetting::setImageList(QStringList imageList)
{
    m_imageList = imageList;
    ui->cb_image->clear();
    ui->cb_image->addItems(imageList);
}

void ContainerSetting::setNetworkInfos(QMultiMap<int, QString> networksMap)
{
    m_networksMap = networksMap;
    setNodeNetworkList(ui->cb_node->currentData().toInt());
}

void ContainerSetting::getContainerInspect(int nodeID, const QString containerID)
{
    m_nodeID = nodeID;
    m_containerID = containerID;
    Container::getInstance().containerInspect(m_objId, nodeID, containerID.toStdString());
}

void ContainerSetting::getTemplateInspect()
{
    // 获取模板下拉框中的当前模板绑定的模板id
    auto templateId = ui->cb_template->currentData().toInt();
    m_templateId = templateId;

    Container::getInstance().inspectTemplate(m_objId, templateId);
}

void ContainerSetting::getTemplateInspect(int templateID)
{
    m_templateId = templateID;
    Container::getInstance().inspectTemplate(m_objId, templateID);
}

bool ContainerSetting::eventFilter(QObject *obj, QEvent *ev)
{
    if (obj == ui->cb_image && ev->type() == QEvent::MouseButtonPress)
    {
        refreshImageListForCurrentNode();
    }

    if (obj == ui->btn_tab_add && ev->type() == QEvent::MouseButtonPress)
    {
        auto mouseEvent = static_cast<QMouseEvent *>(ev);
        int x = ui->btn_tab_add->width() / 2 - m_addMenu->sizeHint().width() / 2;
        int y = ui->btn_tab_add->height() + 2;
        QPoint menuPos(x, y);
        m_addMenu->popup(ui->btn_tab_add->mapToGlobal(menuPos));
        return true;
    }
    return QWidget::eventFilter(obj, ev);
}

void ContainerSetting::initUI()
{
    setWindowIcon(QIcon(":/images/logo.png"));
    setWindowModality(Qt::ApplicationModal);
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowFlags(Qt::WindowCloseButtonHint);
    setFixedSize(840, 700);

    ui->lineEdit_name->setMaxLength(50);
    ui->lineEdit_name->setPlaceholderText(tr("Please input 2 to 50 characters"));
    ui->lineEdit_host_name->setMaxLength(50);
    ui->lineEdit_host_name->setPlaceholderText(tr("Please input 0 to 50 characters"));
    ui->btn_tip_name->setIcon(QIcon(":/images/tips.svg"));
    ui->btn_tip_name->setToolTip(tr("Only letter, digit or ._- three special characters;\nThe first characters must be letter or digit"));
    ui->lineEdit_describe->setMaxLength(200);
    ui->lineEdit_describe->setPlaceholderText(tr("Please input 0 to 200 characters"));

    ui->tabWidget->setFocusPolicy(Qt::NoFocus);
    ui->tabWidget->setAttribute(Qt::WA_StyledBackground);
    ui->btn_tab_add->setIcon(QIcon(":/images/addition.svg"));
    ui->btn_tab_add->setText(tr("Add"));
    ui->btn_tab_add->installEventFilter(this);
    m_addMenu = new QMenu(this);
    QAction *act = m_addMenu->addAction(tr("Network"));
    act->setData(TAB_CONFIG_GUIDE_ITEM_TYPE_NETWORK_CARD);
    QAction *diskAct = m_addMenu->addAction(tr("Disk"));
    diskAct->setData(TAB_CONFIG_GUIDE_ITEM_TYPE_DISK);
    m_addMenu->setObjectName("addMenu");
    connect(m_addMenu, &QMenu::triggered, this, &ContainerSetting::onAddItem);

    m_baseConfStack = new QStackedWidget(ui->tab_base_config);
    QLayout *baseLayout = ui->tab_base_config->layout();
    baseLayout->addWidget(m_baseConfStack);

    m_advancedConfStack = new QStackedWidget(ui->tab_advanced_config);
    QLayout *advancedLayout = ui->tab_advanced_config->layout();
    advancedLayout->addWidget(m_advancedConfStack);

    m_securityConfStack = new QStackedWidget(ui->tab_security_config);
    QLayout *securityLayout = ui->tab_security_config->layout();
    securityLayout->addWidget(m_securityConfStack);

    // 创建tabwidget中侧边栏
    QList<QPair<QString, QString>> baseConfItemInfo = {
        {CPU, ":/images/container-cpu.svg"},
        {MEMORY, ":/images/container-memory.svg"},
        {DISK, ":/images/container-disk.svg"},
        {NETWORK_CARD, ":/images/container-net-card.svg"}};
    for (int i = 0; i < baseConfItemInfo.count(); i++)
    {
        QString name = baseConfItemInfo.at(i).first;
        GuideItem *item = createGuideItem(ui->listwidget_base_config,
                                          name,
                                          GUIDE_ITEM_TYPE_NORMAL,
                                          baseConfItemInfo.at(i).second);
        m_baseItems.append(item);
    }
    m_baseItems.first()->setSelected(true);
    ui->listwidget_base_config->setCurrentRow(0);

    QList<QPair<QString, QString>> advancedConfItemInfo = {{CMD, ":/images/container-cmd.png"},
                                                           {ENVS, ":/images/container-env.png"},
                                                           {VOLUMES, ":/images/container-volumes.png"},
                                                           {HIGH_AVAILABILITY, ":/images/container-high-avail.png"},
                                                           {IPC, ":/images/container-IPC.svg"}};
    for (int i = 0; i < advancedConfItemInfo.count(); i++)
    {
        QString name = advancedConfItemInfo.at(i).first;
        GuideItem *item = createGuideItem(ui->listWidget_advanced_config,
                                          name,
                                          GUIDE_ITEM_TYPE_NORMAL,
                                          advancedConfItemInfo.at(i).second);
        m_advancedItems.append(item);
    }
    m_advancedItems.first()->setSelected(true);
    ui->listWidget_advanced_config->setCurrentRow(0);

    QList<QPair<QString, QString>> securityConfItemInfo = {{FILE_PROTECT, ":/images/container-file-protect.png"},
                                                           {PROCESS_SECURITY, ":/images/process-security.png"},
                                                           {NETWORK_ACCESS_CONTROL, ":/images/net-access-control.png"},
                                                           {NETWORK_PROCESS_WHITE_LIST, ":/images/net-process-white-list.png"},
                                                           {START_STOP_CONTROL, ":/images/cmd_operation.png"},
                                                           {SECURITY_LEVEL_CONFIGURATION, ":/images/container-sercurity-level.svg"}};
    for (int i = 0; i < securityConfItemInfo.count(); i++)
    {
        QString name = securityConfItemInfo.at(i).first;
        GuideItem *item = createGuideItem(ui->listWidget_security_config,
                                          name,
                                          GUIDE_ITEM_TYPE_NORMAL,
                                          securityConfItemInfo.at(i).second);
        m_securityItems.append(item);
    }
    m_securityItems.first()->setSelected(true);
    ui->listWidget_security_config->setCurrentRow(0);

    initSummaryUI();
    initBaseConfPages();
    initAdvancedConfPages();
    initSecurityConfPages();

    QList<QComboBox *> cbList = this->findChildren<QComboBox *>();
    foreach (auto cb, cbList)
    {
        cb->setItemDelegate(new QStyledItemDelegate(this));
    }

    connect(ui->listwidget_base_config, &QListWidget::itemClicked, this, &ContainerSetting::onItemClicked);
    connect(ui->listWidget_advanced_config, &QListWidget::currentItemChanged, this, &ContainerSetting::onAdvancedItemChanged);
    connect(ui->listWidget_security_config, &QListWidget::itemClicked, this, &ContainerSetting::onItemClicked);
    connect(ui->btn_confirm, &QToolButton::clicked, this, &ContainerSetting::onConfirm);
    connect(ui->btn_cancel, &QToolButton::clicked, this, &ContainerSetting::close);
    connect(ui->cb_node, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &ContainerSetting::onNodeSelectedChanged);
    connect(ui->cb_template, QOverload<const QString &>::of(&QComboBox::activated), this, &ContainerSetting::onTempSelectedChanged);
    ui->cb_image->installEventFilter(this);
}

void ContainerSetting::initSummaryUI()
{
    ui->label_template_name->hide();
    ui->cb_template->hide();
    ui->lineEdit_describe->setTextMargins(10, 0, 0, 0);
    ui->lineEdit_name->setTextMargins(10, 0, 0, 0);
    ui->lineEdit_host_name->setTextMargins(10, 0, 0, 0);
    ui->label_3->hide();
    ui->lineEdit_host_name->hide();
    switch (m_type)
    {
    case CONTAINER_SETTING_TYPE_CONTAINER_CREATE:
    {
        setWindowTitle(tr("Create Container"));
        break;
    }
    case CONTAINER_SETTING_TYPE_CONTAINER_EDIT:
    {
        setWindowTitle(tr("Edit Container"));
        ui->btn_tip_name->hide();
        ui->cb_image->setEnabled(false);
        ui->cb_image->setStyleSheet("#cb_image{border:none;margin-left:0px;padding-left:0px;}"
                                    "#cb_image::down-arrow{image:none;}");
        ui->cb_node->setEnabled(false);
        ui->cb_node->setStyleSheet("#cb_node{border:none;margin-left:0px;padding-left:0px;}"
                                   "#cb_node::down-arrow{image:none;}");
        ui->lineEdit_name->setReadOnly(true);
        ui->lineEdit_name->setStyleSheet("#lineEdit_name{border:none;background:#ffffff;}");
        ui->lineEdit_name->setTextMargins(0, 0, 0, 0);
        ui->lineEdit_host_name->setReadOnly(true);
        ui->lineEdit_host_name->setStyleSheet("#lineEdit_host_name{border:none;background:#ffffff;}");
        ui->lineEdit_host_name->setTextMargins(0, 0, 0, 0);
        ui->lineEdit_describe->setTextMargins(0, 0, 0, 0);
        ui->lineEdit_describe->setReadOnly(true);
        ui->lineEdit_describe->setStyleSheet("QLineEdit{border:none;}"
                                             "QToolTip{"
                                             "background-color: rgb(255,255,255);"
                                             "color:#000000;"
                                             "border-radius: 6px;"
                                             "border:0px solid rgb(0,0,0);"
                                             "outline:none; "
                                             "min-height:30px;"
                                             "}");
        break;
    }
    case CONTAINER_SETTING_TYPE_TEMPLATE_CREATE:
        setWindowTitle(tr("Create template"));
        ui->label->setText(tr("Container template:"));
        break;
    case CONTAINER_SETTING_TYPE_TEMPLATE_EDIT:
        setWindowTitle(tr("Edit template"));
        break;
    case CONTAINER_SETTING_TYPE_CONTAINER_CREATE_FROM_TEMPLATE:
    {
        setWindowTitle(tr("Create container from template"));
        ui->label_template_name->show();
        ui->cb_template->show();
        break;
    }
    case CONTAINER_SETTING_TYPE_CONTAINER_GENERATE_TEMPLATE:
    {
        setWindowTitle(tr("Generate template"));
        ui->cb_image->setEnabled(false);
        ui->cb_image->setStyleSheet("#cb_image{border:none;margin-left:0px;padding-left:0px;}"
                                    "#cb_image::down-arrow{image:none;}");
        ui->label->setText(tr("Container template:"));
        break;
    }
    default:
        break;
    }
}

void ContainerSetting::initConnection()
{
    switch (m_type)
    {
    case CONTAINER_SETTING_TYPE_CONTAINER_EDIT:
        connect(&Container::getInstance(), &Container::containerInspectFinished, this, &ContainerSetting::getContainerInspectResult);
        connect(&Container::getInstance(), &Container::updateContainerFinished, this, &ContainerSetting::getUpdateContainerResult);
        break;
    case CONTAINER_SETTING_TYPE_CONTAINER_CREATE:
        connect(&Container::getInstance(), &Container::createContainerFinished, this, &ContainerSetting::getCreateContainerResult);
        break;
    case CONTAINER_SETTING_TYPE_TEMPLATE_CREATE:
        connect(&Container::getInstance(), &Container::createTemplateFinished, this, &ContainerSetting::getCreateTemplateFinishResult);
        break;
    case CONTAINER_SETTING_TYPE_TEMPLATE_EDIT:
        connect(&Container::getInstance(), &Container::inspectTemplateFinished, this, &ContainerSetting::getInspectTemplateFinishResult);
        connect(&Container::getInstance(), &Container::updateTemplateFinished, this, &ContainerSetting::getUpdateTemplateFinishedResult);
        break;
    case CONTAINER_SETTING_TYPE_CONTAINER_CREATE_FROM_TEMPLATE:
        connect(&Container::getInstance(), &Container::inspectTemplateFinished, this, &ContainerSetting::getInspectTemplateFinishResult);
        connect(&Container::getInstance(), &Container::createContainerFinished, this, &ContainerSetting::getCreateContainerResult);
        break;
    case CONTAINER_SETTING_TYPE_CONTAINER_GENERATE_TEMPLATE:
        connect(&Container::getInstance(), &Container::containerInspectFinished, this, &ContainerSetting::getContainerInspectResult);
        connect(&Container::getInstance(), &Container::createTemplateFinished, this, &ContainerSetting::getCreateTemplateFinishResult);
        break;
    default:
        break;
    }

    connect(&Image::getInstance(), &Image::listImageFinished, this, &ContainerSetting::getListImageFinishedResult, Qt::UniqueConnection);
}

void ContainerSetting::loadSettings()
{
    auto key = QString("%1/%2").arg(SETTINGS_FORMAT_GROUP_ENV).arg(SETTINGS_FORMAT_KEY_AVAILABLE);
    m_envEditable = m_settings->value(key).toBool();

    key = QString("%1/%2").arg(SETTINGS_FORMAT_GROUP_VOLUMES).arg(SETTINGS_FORMAT_KEY_AVAILABLE);
    m_volumesEditable = m_settings->value(key).toBool();

    KLOG_DEBUG() << "Get container setting: envEditable = " << m_envEditable << ", volumesEditable = " << m_volumesEditable;
}

GuideItem *ContainerSetting::createGuideItem(QListWidget *parent, QString text, int type, QString icon)
{
    QListWidgetItem *newItem = nullptr;
    GuideItem *customItem = nullptr;

    newItem = new QListWidgetItem(parent);

    customItem = new GuideItem(text, icon, type, parent);
    if (text == NETWORK_CARD)
    {
        customItem->setDeleteBtn();
        ++m_netWorkCount;
        if (m_netWorkCount == 1)
        {
            customItem->setName(QString("%1%2").arg(text).arg("1"));
            customItem->setDeleteBtnVisible(false);
        }
        connect(customItem, &GuideItem::sigDeleteItem, this, &ContainerSetting::onDelItem);
    }
    else if (text == DISK)
    {
        customItem->setDeleteBtn();
        ++m_diskCount;
        if (m_diskCount == 1)
        {
            customItem->setName(QString("%1%2").arg(text).arg("1"));
            customItem->setDeleteBtnVisible(false);
        }
        connect(customItem, &GuideItem::sigDeleteItem, this, &ContainerSetting::onDelItem);
    }
    customItem->setTipLinePosition(TIP_LINE_POSITION_RIGHT);
    parent->addItem(newItem);
    parent->setItemWidget(newItem, customItem);
    newItem->setTextAlignment(Qt::AlignVCenter);
    newItem->setSizeHint(QSize(220, 30));
    return customItem;
}

GuideItem *ContainerSetting::createGuideItemAt(QListWidget *parent, int row, QString text, int type, QString icon)
{
    if (!parent)
        return nullptr;

    QListWidgetItem *newItem = new QListWidgetItem();
    parent->insertItem(row, newItem);

    GuideItem *customItem = new GuideItem(text, icon, type, parent);
    if (text == NETWORK_CARD)
    {
        customItem->setDeleteBtn();
        ++m_netWorkCount;
        if (m_netWorkCount == 1)
        {
            customItem->setName(QString("%1%2").arg(text).arg("1"));
            customItem->setDeleteBtnVisible(false);
        }
        connect(customItem, &GuideItem::sigDeleteItem, this, &ContainerSetting::onDelItem);
    }
    else if (text == DISK)
    {
        customItem->setDeleteBtn();
        ++m_diskCount;
        if (m_diskCount == 1)
        {
            customItem->setName(QString("%1%2").arg(text).arg("1"));
            customItem->setDeleteBtnVisible(false);
        }
        connect(customItem, &GuideItem::sigDeleteItem, this, &ContainerSetting::onDelItem);
    }

    customItem->setTipLinePosition(TIP_LINE_POSITION_RIGHT);
    parent->setItemWidget(newItem, customItem);
    newItem->setTextAlignment(Qt::AlignVCenter);
    newItem->setSizeHint(QSize(220, 30));
    return customItem;
}

int ContainerSetting::firstBaseItemIndex(QString itemText) const
{
    for (int i = 0; i < m_baseItems.size(); ++i)
    {
        auto it = m_baseItems.at(i);
        if (it && it->getItemText() == itemText)
            return i;
    }
    return -1;
}

void ContainerSetting::initBaseConfPages()
{
    CPUConfTab *cpuInfoTab = new CPUConfTab(ui->tab_base_config);
    m_baseConfStack->addWidget(cpuInfoTab);

    MemoryConfTab *memoryConfTab = new MemoryConfTab(ui->tab_base_config);
    m_baseConfStack->addWidget(memoryConfTab);

    DiskConfTab *diskConfTab = new DiskConfTab(ui->tab_base_config);
    m_baseConfStack->addWidget(diskConfTab);
    m_diskPages.append(diskConfTab);

    NetworkConfTab *networkConfTab = new NetworkConfTab(ui->tab_base_config);
    m_baseConfStack->addWidget(networkConfTab);
    m_netWorkPages.append(networkConfTab);
}

void ContainerSetting::initAdvancedConfPages()
{
    CmdConfTab *cmdConfTab = new CmdConfTab(m_type, ui->tab_advanced_config);
    m_advancedConfStack->addWidget(cmdConfTab);

    EnvsConfTab *envsConfTab = new EnvsConfTab(ui->tab_advanced_config);
    m_advancedConfStack->addWidget(envsConfTab);

    VolumesConfTab *volumesConfTab = new VolumesConfTab(ui->tab_advanced_config);
    m_advancedConfStack->addWidget(volumesConfTab);

    HighAvailabilityTab *highAvailabilityTab = new HighAvailabilityTab(ui->tab_advanced_config);
    m_advancedConfStack->addWidget(highAvailabilityTab);

    IPCTab *ipcTab = new IPCTab(ui->tab_advanced_config);
    m_advancedConfStack->addWidget(ipcTab);
}

void ContainerSetting::initSecurityConfPages()
{
    SecurityListTab *fileProtectTab = new SecurityListTab(PROTECT_FILE_LIST, ui->tab_security_config);
    m_securityConfStack->addWidget(fileProtectTab);

    SecurityListTab *processWhiteList = new SecurityListTab(EXEC_WHITELIST, ui->tab_security_config);
    m_securityConfStack->addWidget(processWhiteList);

    NetworkAccessCtlTab *netAccessCtlTab = new NetworkAccessCtlTab(ui->tab_security_config);
    m_securityConfStack->addWidget(netAccessCtlTab);

    SecurityListTab *netWorkProcessWhiteList = new SecurityListTab(NET_EXEC_WHITELIST, ui->tab_security_config);
    m_securityConfStack->addWidget(netWorkProcessWhiteList);

    StartStopControlTab *startStopCtlTab = new StartStopControlTab(ui->tab_security_config);
    m_securityConfStack->addWidget(startStopCtlTab);

    SecurityLevelTab *securityLevelTab = new SecurityLevelTab(ui->tab_security_config);
    m_securityConfStack->addWidget(securityLevelTab);
    updateSecurityPages(LEVEL_NUM_5);

    connect(securityLevelTab, &SecurityLevelTab::levelChanged, this, &ContainerSetting::updateSecurityPages);
}

void ContainerSetting::showLongText(QLineEdit *lineEdit, QString orgText)
{
    QString newStr = orgText;
    QFontMetrics fontWidth(lineEdit->font());
    QString elideNote = fontWidth.elidedText(newStr, Qt::ElideRight, lineEdit->width());
    lineEdit->setText(elideNote);
    lineEdit->setToolTip(tooptipWordWrap(orgText));
    lineEdit->setCursorPosition(0);
}

QString ContainerSetting::tooptipWordWrap(const QString &org)
{
    QString result;
    QFontMetrics fm(fontMetrics());
    int textWidthInPxs = fm.width(org);
    const int rear = org.length();
    int pre = 0, vernier = 1;
    unsigned int pickUpWidthPxs = 0;
    QString pickUp;

    if (textWidthInPxs <= width())
    {
        result = org;
        return result;
    }

    while (vernier <= rear)
    {
        pickUp = org.mid(pre, vernier - pre);
        pickUpWidthPxs = fm.width(pickUp);
        if (pickUpWidthPxs >= width())
        {
            result += pickUp + "\n";  // 插入换行符，或者使用<br/>标签
            pre = vernier;
            pickUpWidthPxs = 0;
        }
        ++vernier;
    }

    if (pickUpWidthPxs < width() && !pickUp.isEmpty())
    {
        result += pickUp;
    }

    return result;
}

void ContainerSetting::deleteItem(QString itemText, int row)
{
    if (itemText == NETWORK_CARD)
    {
        QListWidgetItem *delItem = ui->listwidget_base_config->takeItem(row);
        m_baseItems.removeAt(row);
        auto page = m_baseConfStack->widget(row);
        m_baseConfStack->removeWidget(page);
        m_netWorkPages.removeOne(qobject_cast<NetworkConfTab *>(page));
        --m_netWorkCount;

        delete page;
        page = nullptr;
        delete delItem;
        delItem = nullptr;
    }
    else if (itemText == DISK)
    {
        QListWidgetItem *delItem = ui->listwidget_base_config->takeItem(row);
        m_baseItems.removeAt(row);
        auto page = m_baseConfStack->widget(row);
        m_baseConfStack->removeWidget(page);
        m_diskPages.removeOne(qobject_cast<DiskConfTab *>(page));
        --m_diskCount;

        delete page;
        page = nullptr;
        delete delItem;
        delItem = nullptr;
    }
}

void ContainerSetting::updateRemovableItem(QString itemText)
{
    int count = 1;
    if (m_netWorkCount > 1)
    {
        for (int i = 0; i < m_baseItems.count(); i++)
        {
            GuideItem *item = m_baseItems.at(i);
            if (item->getItemText() == itemText)
            {
                item->setDeleteBtnVisible(true);
                item->setName(QString("%1%2").arg(itemText).arg(count++));
            }
        }
    }
    else if (m_netWorkCount == 1)
    {
        for (int i = 0; i < m_baseItems.count(); i++)
        {
            GuideItem *item = m_baseItems.at(i);
            if (item->getItemText() == itemText)
            {
                item->setDeleteBtnVisible(false);
                item->setName(QString("%1%2").arg(itemText).arg(count++));
            }
        }
    }

    if (itemText == DISK)
    {
        count = 1;
        bool rootDiskMarked = false;
        for (int i = 0; i < m_baseItems.count(); i++)
        {
            GuideItem *item = m_baseItems.at(i);
            if (item->getItemText() != itemText)
                continue;

            // 根磁盘（第一个磁盘）永远不可删除；其余额外磁盘可删除。
            if (!rootDiskMarked)
            {
                item->setDeleteBtnVisible(false);
                rootDiskMarked = true;
            }
            else
            {
                item->setDeleteBtnVisible(true);
            }
            item->setName(QString("%1%2").arg(itemText).arg(count++));
        }
    }
}

void ContainerSetting::setNodeNetworkList(int nodeId)
{
    QList<QString> networks = m_networksMap.values(nodeId);
    KLOG_DEBUG() << "Set network list of node " << nodeId << ": " << networks;
    foreach (auto networkPage, m_netWorkPages)
    {
        networkPage->initVirtNetworkInfo(networks);
    }
}

bool ContainerSetting::validateNetworkStaticIpAndArp()
{
    if (!(m_type == CONTAINER_SETTING_TYPE_CONTAINER_CREATE ||
          m_type == CONTAINER_SETTING_TYPE_CONTAINER_CREATE_FROM_TEMPLATE ||
          m_type == CONTAINER_SETTING_TYPE_CONTAINER_EDIT))
    {
        return true;
    }

    QStringList usedIps;
    for (auto *networkPage : m_netWorkPages)
    {
        QString e;
        if (!networkPage->hasRequiredStaticIpv4ForSecureContainer(e))
        {
            MessageDialog::message(tr("Network configuration"),
                                   tr("Input error"),
                                   e,
                                   ":/images/error.svg",
                                   MessageDialog::StandardButton::Ok);
            return false;
        }
        const QString ip = networkPage->staticIpv4Text();
        if (usedIps.contains(ip))
        {
            MessageDialog::message(tr("Network configuration"),
                                   tr("Input error"),
                                   tr("容器IP冲突，请重新输入"),
                                   ":/images/error.svg",
                                   MessageDialog::StandardButton::Ok);
            return false;
        }
        usedIps.append(ip);
    }
    for (auto *networkPage : m_netWorkPages)
    {
        QString detail;
        if (!networkPage->probeStaticIpv4ArpConflict(detail))
        {
            MessageDialog::message(tr("Network configuration"),
                                   tr("Input error"),
                                   detail,
                                   ":/images/error.svg",
                                   MessageDialog::StandardButton::Ok);
            return false;
        }
    }
    return true;
}

bool ContainerSetting::writeContainerConfig(container::ContainerConfigs *cntrCfg)
{
    QString errMsg = "";

    // volume mounts
    auto volumePage = qobject_cast<VolumesConfTab *>(m_advancedConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_ITEM_VOLUMES));
    if (!volumePage->getVolumeInfo(cntrCfg, errMsg))
    {
        MessageDialog::message(tr("Volumes Data"),
                               tr("Input error"),
                               errMsg,
                               ":/images/error.svg",
                               MessageDialog::StandardButton::Ok);
        return false;
    }

    if (!validateNetworkStaticIpAndArp())
        return false;

    foreach (auto networkPage, m_netWorkPages)
    {
        networkPage->getNetworkInfo(cntrCfg);
    }

    QMap<QString, bool> netInterface;
    for (auto network : cntrCfg->networks())
    {
        if (netInterface[network.interface().data()])
        {
            // 虚拟网卡重复绑定，请重新选择
            MessageDialog::message(windowTitle(),
                                   tr("Input error"),
                                   tr("Virtual network card is bound repeatedly, please reselect"),
                                   ":/images/error.svg",
                                   MessageDialog::StandardButton::Ok);
            return false;
        }

        netInterface[network.interface().data()] = true;
    }

    // cmd
    auto cmdPage = qobject_cast<CmdConfTab *>(m_advancedConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_ITEM_CMD));
    cmdPage->getCMDInfo(cntrCfg);
    // env
    auto envPage = qobject_cast<EnvsConfTab *>(m_advancedConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_ITEM_ENVS));
    if (!envPage->getEnvInfo(cntrCfg, errMsg))
    {
        MessageDialog::message(tr("Env Data"),
                               tr("Input error"),
                               errMsg,
                               ":/images/error.svg",
                               MessageDialog::StandardButton::Ok);
        return false;
    }

    // High
    auto policy = cntrCfg->mutable_restart_policy();
    auto highAvailabilityPage = qobject_cast<HighAvailabilityTab *>(m_advancedConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_HIGH_AVAILABILITY));
    highAvailabilityPage->getRestartPolicy(policy);

    auto miskConfig = cntrCfg->mutable_misc_config();
    highAvailabilityPage->getAppHighAvailPolicy(miskConfig);

    // ipc
    auto ipcPage = qobject_cast<IPCTab *>(m_advancedConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_IPC));
    cntrCfg->set_ipcname(ipcPage->getIPC().toStdString());

    auto limit = cntrCfg->mutable_resource_limit();

    // cpu
    auto cpuPage = qobject_cast<CPUConfTab *>(m_baseConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_CPU));
    if (!cpuPage->getCPUInfo(limit, errMsg))
    {
        MessageDialog::message(tr("CPU Data"),
                               tr("Input error"),
                               errMsg,
                               ":/images/error.svg",
                               MessageDialog::StandardButton::Ok);
        return false;
    }

    // disk
    auto diskPage = qobject_cast<DiskConfTab *>(m_baseConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_DISK));
    // 获取磁盘大小限制
    if (!diskPage->getDiskLimit(limit, errMsg))
    {
        MessageDialog::message(tr("Disk Data"),
                               tr("Input error"),
                               errMsg,
                               ":/images/error.svg",
                               MessageDialog::StandardButton::Ok);
        return false;
    }
    diskPage->getSpeed(limit);

    // extra disks
    cntrCfg->clear_disks();
    // m_diskPages[0] 为根盘页（不写入 disks），其余为额外磁盘
    for (int i = 1; i < m_diskPages.size(); ++i)
    {
        auto page = m_diskPages.at(i);
        if (!page)
            continue;
        QString diskErr;
        auto d = cntrCfg->add_disks();
        if (!page->getExtraDiskInfo(d, diskErr))
        {
            MessageDialog::message(tr("Disk Data"),
                                   tr("Input error"),
                                   diskErr,
                                   ":/images/error.svg",
                                   MessageDialog::StandardButton::Ok);
            errMsg = diskErr;
            return false;
        }
    }

    // memory
    auto memoryPage = qobject_cast<MemoryConfTab *>(m_baseConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_MEMORY));
    if (!memoryPage->getMemoryInfo(limit, errMsg))
    {
        MessageDialog::message(tr("Memory Data"),
                               tr("Input error"),
                               errMsg,
                               ":/images/error.svg",
                               MessageDialog::StandardButton::Ok);
        return false;
    }

    // security
    auto securityCfg = cntrCfg->mutable_security_config();

    auto fileProtectPage = qobject_cast<SecurityListTab *>(m_securityConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_FILE_PROTECT));
    if (!fileProtectPage->getSecurityListInfo(securityCfg, errMsg))
    {
        MessageDialog::message(windowTitle(),
                               tr("Input error"),
                               errMsg,
                               ":/images/error.svg",
                               MessageDialog::StandardButton::Ok);
        return false;
    }
    auto processProtectPage = qobject_cast<SecurityListTab *>(m_securityConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_PROCESS_SECURITY));
    if (!processProtectPage->getSecurityListInfo(securityCfg, errMsg))
    {
        MessageDialog::message(windowTitle(),
                               tr("Input error"),
                               errMsg,
                               ":/images/error.svg",
                               MessageDialog::StandardButton::Ok);
        return false;
    }

    auto netProcessProtectPage = qobject_cast<SecurityListTab *>(m_securityConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_NETWORK_PROCESS_WHITE_LIST));
    if (!netProcessProtectPage->getSecurityListInfo(securityCfg, errMsg))
    {
        MessageDialog::message(windowTitle(),
                               tr("Input error"),
                               errMsg,
                               ":/images/error.svg",
                               MessageDialog::StandardButton::Ok);
        return false;
    }

    auto networkAccessCtlPage = qobject_cast<NetworkAccessCtlTab *>(m_securityConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_NETWORK_ACCESS_CONTROL));
    networkAccessCtlPage->getNetworkAccessInfo(securityCfg);

    auto startStopCtlPage = qobject_cast<StartStopControlTab *>(m_securityConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_START_STOP_CONTROL));
    securityCfg->set_disable_cmd_operation(startStopCtlPage->getStartStopInfo());

    auto securityLevelTab = qobject_cast<SecurityLevelTab *>(m_securityConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_SECURITY_LEVEL));
    int level = LEVEL_NUM_4;
    bool networkAccessCtl = false;
    securityLevelTab->getSecurityInfo(level, networkAccessCtl);
    securityCfg->set_security_level_template(level);
    securityCfg->set_network_access_controll(networkAccessCtl);

    return true;
}

void ContainerSetting::createContainer()
{
    ui->btn_confirm->setEnabled(false);

    container::CreateRequest request;
    request.set_node_id(ui->cb_node->currentData().toInt());
    auto cntrCfg = request.mutable_configs();
    // cntrCfg->set_container_id("");
    cntrCfg->set_uuid("");

    /* 去掉名称的前后空格 */
    QString contName = ui->lineEdit_name->text().trimmed();
    if (contName.isEmpty())
    {
        MessageDialog::message(windowTitle(),
                               tr("Input error"),
                               tr("Please input container name"),
                               ":/images/error.svg",
                               MessageDialog::StandardButton::Ok);
        ui->btn_confirm->setEnabled(true);
        return;
    }

    cntrCfg->set_name(contName.toStdString());

    cntrCfg->set_hostname("");

    // cntrCfg->set_name(ui->lineEdit_name->text().toStdString());
    // cntrCfg->set_status("");
    cntrCfg->set_desc(ui->lineEdit_describe->text().toStdString());
    cntrCfg->set_image(ui->cb_image->currentText().toStdString());

    if (writeContainerConfig(cntrCfg))
    {
	KLOG_INFO() << "createRequest:" << request.DebugString().data();
        Container::getInstance().createContainer(m_objId, request);
    }
    else
    {
        ui->btn_confirm->setEnabled(true);
    }
}

void ContainerSetting::updateContainer()
{
    QString errMsg = "";
    container::UpdateRequest request;
    request.set_node_id(m_nodeID);
    request.set_container_id(m_containerID.toStdString());

    auto rsrcCfg = request.mutable_resource_limit();
    auto cpuPage = qobject_cast<CPUConfTab *>(m_baseConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_CPU));
    if (!cpuPage->getCPUInfo(rsrcCfg, errMsg))
    {
        MessageDialog::message(tr("CPU Data"),
                               tr("Input error"),
                               errMsg,
                               ":/images/error.svg",
                               MessageDialog::StandardButton::Ok);
        return;
    }

    auto memoryPage = qobject_cast<MemoryConfTab *>(m_baseConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_MEMORY));
    if (!memoryPage->getMemoryInfo(rsrcCfg, errMsg))
    {
        MessageDialog::message(tr("Memory Data"),
                               tr("Input error"),
                               errMsg,
                               ":/images/error.svg",
                               MessageDialog::StandardButton::Ok);
        return;
    }

    // disk
    auto diskPage = qobject_cast<DiskConfTab *>(m_baseConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_DISK));
    // 获取磁盘大小限制（验证由后台API处理）
    if (!diskPage->getDiskLimit(rsrcCfg, errMsg))
    {
        MessageDialog::message(tr("Disk Data"),
                               tr("Input error"),
                               errMsg,
                               ":/images/error.svg",
                               MessageDialog::StandardButton::Ok);
        return;
    }
    diskPage->getSpeed(rsrcCfg);

    // extra disks（新增/删盘/改容量须离线；读写限速可运行中修改）
    request.clear_disks();
    request.set_set_disks(true);
    for (int i = 1; i < m_diskPages.size(); ++i)
    {
        auto page = m_diskPages.at(i);
        if (!page)
            continue;
        QString diskErr;
        auto d = request.add_disks();
        if (!page->getExtraDiskInfo(d, diskErr))
        {
            MessageDialog::message(tr("Disk Data"),
                                   tr("Input error"),
                                   diskErr,
                                   ":/images/error.svg",
                                   MessageDialog::StandardButton::Ok);
            return;
        }
    }

    auto policy = request.mutable_restart_policy();
    auto highAvailabilityPage = qobject_cast<HighAvailabilityTab *>(m_advancedConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_HIGH_AVAILABILITY));
    highAvailabilityPage->getRestartPolicy(policy);

    auto miskConfig = request.mutable_misc_config();
    highAvailabilityPage->getAppHighAvailPolicy(miskConfig);

    if (!validateNetworkStaticIpAndArp())
        return;

    foreach (auto networkPage, m_netWorkPages)
    {
        networkPage->getNetworkInfo(&request);
    }

    QMap<QString, bool> netInterface;
    for (auto network : request.networks())
    {
        if (netInterface[network.interface().data()])
        {
            MessageDialog::message(windowTitle(),
                                   tr("Input error"),
                                   tr("Virtual network card is bound repeatedly, please reselect"),
                                   ":/images/error.svg",
                                   MessageDialog::StandardButton::Ok);
            return;
        }

        netInterface[network.interface().data()] = true;
    }

    // security
    auto securityCfg = request.mutable_security_config();

    auto fileProtectPage = qobject_cast<SecurityListTab *>(m_securityConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_FILE_PROTECT));
    if (!fileProtectPage->getSecurityListInfo(securityCfg, errMsg))
    {
        MessageDialog::message(windowTitle(),
                               tr("Input error"),
                               errMsg,
                               ":/images/error.svg",
                               MessageDialog::StandardButton::Ok);
        return;
    }

    auto processProtectPage = qobject_cast<SecurityListTab *>(m_securityConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_PROCESS_SECURITY));
    if (!processProtectPage->getSecurityListInfo(securityCfg, errMsg))
    {
        MessageDialog::message(windowTitle(),
                               tr("Input error"),
                               errMsg,
                               ":/images/error.svg",
                               MessageDialog::StandardButton::Ok);
        return;
    }

    auto netProcessProtectPage = qobject_cast<SecurityListTab *>(m_securityConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_NETWORK_PROCESS_WHITE_LIST));
    if (!netProcessProtectPage->getSecurityListInfo(securityCfg, errMsg))
    {
        MessageDialog::message(windowTitle(),
                               tr("Input error"),
                               errMsg,
                               ":/images/error.svg",
                               MessageDialog::StandardButton::Ok);
        return;
    }

    auto networkAccessCtlPage = qobject_cast<NetworkAccessCtlTab *>(m_securityConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_NETWORK_ACCESS_CONTROL));
    networkAccessCtlPage->getNetworkAccessInfo(securityCfg);

    auto startStopCtlPage = qobject_cast<StartStopControlTab *>(m_securityConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_START_STOP_CONTROL));
    securityCfg->set_disable_cmd_operation(startStopCtlPage->getStartStopInfo());

    auto securityLevelTab = qobject_cast<SecurityLevelTab *>(m_securityConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_SECURITY_LEVEL));
    int level = LEVEL_NUM_4;
    bool networkAccessCtl = false;
    securityLevelTab->getSecurityInfo(level, networkAccessCtl);

    securityCfg->set_security_level_template(level);
    securityCfg->set_network_access_controll(networkAccessCtl);

    // volume mounts
    auto volumePage = qobject_cast<VolumesConfTab *>(m_advancedConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_ITEM_VOLUMES));
    if (!volumePage->getVolumeInfo(&request, errMsg))
    {
        MessageDialog::message(tr("Volumes Data"),
                               tr("Input error"),
                               errMsg,
                               ":/images/error.svg",
                               MessageDialog::StandardButton::Ok);
        return;
    }

    // cmd
    auto cmdPage = qobject_cast<CmdConfTab *>(m_advancedConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_ITEM_CMD));
    cmdPage->getCMDInfo(&request);

    // env
    auto envPage = qobject_cast<EnvsConfTab *>(m_advancedConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_ITEM_ENVS));
    if (!envPage->getEnvInfo(&request, errMsg))
    {
        MessageDialog::message(tr("Env Data"),
                               tr("Input error"),
                               errMsg,
                               ":/images/error.svg",
                               MessageDialog::StandardButton::Ok);
        return;
    }

    // ipc
    auto ipcPage = qobject_cast<IPCTab *>(m_advancedConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_IPC));
    request.set_ipcname(ipcPage->getIPC().toStdString());

    Container::getInstance().updateContainer(m_objId, request);
}

void ContainerSetting::createTemplate()
{
    container::CreateTemplateRequest request;

    auto data = request.mutable_data();
    data->set_node_id(ui->cb_node->currentData().toInt());

    auto cntrCfg = data->mutable_conf();

    cntrCfg->set_name(ui->lineEdit_name->text().trimmed().toStdString());
    cntrCfg->set_hostname(ui->lineEdit_host_name->text().trimmed().toStdString());
    cntrCfg->set_desc(ui->lineEdit_describe->text().toStdString());
    cntrCfg->set_image(ui->cb_image->currentText().toStdString());
    KLOG_DEBUG() << "Get template image:" << ui->cb_image->currentText();

    if (writeContainerConfig(cntrCfg))
    {
        Container::getInstance().createTemplate(m_objId, request);
    }
}

void ContainerSetting::updateTemplate()
{
    container::UpdateTemplateRequest request;
    auto data = request.mutable_data();
    data->set_id(m_templateId);
    data->set_node_id(ui->cb_node->currentData().toInt());

    auto cntrCfg = data->mutable_conf();
    cntrCfg->set_name(ui->lineEdit_name->text().trimmed().toStdString());
    cntrCfg->set_hostname(ui->lineEdit_host_name->text().trimmed().toStdString());
    cntrCfg->set_desc(ui->lineEdit_describe->text().toStdString());
    cntrCfg->set_image(ui->cb_image->currentText().toStdString());
    KLOG_DEBUG() << "Get template image:" << ui->cb_image->currentText();

    if (writeContainerConfig(cntrCfg))
    {
        Container::getInstance().updateTemplate(m_objId, request);
    }
}

void ContainerSetting::onAdvancedItemChanged(QListWidgetItem *current, QListWidgetItem *previous)
{
    auto volumesItem = ui->listWidget_advanced_config->item(TAB_CONFIG_GUIDE_ITEM_TYPE_ITEM_VOLUMES);
    auto customItem = qobject_cast<GuideItem *>(ui->listWidget_advanced_config->itemWidget(volumesItem));

    auto currentItem = qobject_cast<GuideItem *>(ui->listWidget_advanced_config->itemWidget(current));

    if (customItem && currentItem && previous && customItem == currentItem)
    {
        // 点击共享目录侧边栏，弹出二次认证提示框
        if (popupAuthDialog() != QDialog::Accepted)
        {
            current->setSelected(false);

            // 使用 row 索引而不是指针，避免 previous 被删除后导致空指针访问
            int previousRow = ui->listWidget_advanced_config->row(previous);
            QTimer::singleShot(0, this, [this, previousRow]() {
                if (previousRow >= 0 && previousRow < ui->listWidget_advanced_config->count())
                {
                    QListWidgetItem *prevItem = ui->listWidget_advanced_config->item(previousRow);
                    if (prevItem)
                    {
                        ui->listWidget_advanced_config->setCurrentItem(prevItem);
                        prevItem->setSelected(true);
                    }
                }
            });

            return;
        }
    }

    m_advancedConfStack->setCurrentIndex(ui->listWidget_advanced_config->row(current));
    foreach (GuideItem *advancedItem, m_advancedItems)
    {
        if (advancedItem == currentItem)
            advancedItem->setSelected(true);
        else
            advancedItem->setSelected(false);
    }
}

void ContainerSetting::onItemClicked(QListWidgetItem *item)
{
    QListWidget *listwidget = qobject_cast<QListWidget *>(sender());
    GuideItem *guideItem = qobject_cast<GuideItem *>(listwidget->itemWidget(item));
    if (!guideItem)
        return;

    int index = listwidget->row(item);
    if (listwidget == ui->listwidget_base_config)
    {
        m_baseConfStack->setCurrentIndex(index);
        foreach (GuideItem *baseItem, m_baseItems)
        {
            if (baseItem == guideItem)
                baseItem->setSelected(true);
            else
                baseItem->setSelected(false);
        }
    }
    else if (listwidget == ui->listWidget_security_config)
    {
        m_securityConfStack->setCurrentIndex(index);
        foreach (GuideItem *securityItem, m_securityItems)
        {
            if (securityItem == guideItem)
                securityItem->setSelected(true);
            else
                securityItem->setSelected(false);
        }
    }
}

void ContainerSetting::onAddItem(QAction *action)
{
    int type = action->data().toInt();
    switch (type)
    {
    case TAB_CONFIG_GUIDE_ITEM_TYPE_NETWORK_CARD:
    {
        GuideItem *item = createGuideItem(ui->listwidget_base_config,
                                          NETWORK_CARD,
                                          GUIDE_ITEM_TYPE_NORMAL,
                                          ":/images/container-net-card.svg");
        m_baseItems.append(item);
        updateRemovableItem(NETWORK_CARD);
        NetworkConfTab *networkConfPage = new NetworkConfTab(this);
        m_netWorkPages.append(networkConfPage);
        m_baseConfStack->addWidget(networkConfPage);
        int nodeId = ui->cb_node->currentData().toInt();
        networkConfPage->initVirtNetworkInfo(m_networksMap.values(nodeId));
        break;
    }
    case TAB_CONFIG_GUIDE_ITEM_TYPE_DISK:
    {
        if (m_type == CONTAINER_SETTING_TYPE_CONTAINER_EDIT && !isOfflineContainerStatus(m_containerStatus))
        {
            MessageDialog::message(windowTitle(),
                                   tr("Operation not allowed"),
                                   tr("Creating or modifying disks requires the container to be offline."),
                                   ":/images/error.svg",
                                   MessageDialog::StandardButton::Ok);
            break;
        }

        int insertRow = firstBaseItemIndex(NETWORK_CARD);
        if (insertRow < 0)
            insertRow = ui->listwidget_base_config->count();

        GuideItem *item = createGuideItemAt(ui->listwidget_base_config,
                                            insertRow,
                                            DISK,
                                            GUIDE_ITEM_TYPE_NORMAL,
                                            ":/images/container-disk.svg");
        m_baseItems.insert(insertRow, item);
        updateRemovableItem(DISK);
        DiskConfTab *diskPage = new DiskConfTab(this, true);

        // 新增磁盘默认值：磁盘 N，挂载点 /dataN，容量默认 5GB
        const int diskNo = m_diskCount; // createGuideItemAt 内已 ++m_diskCount
        diskPage->setExtraDiskDefaults(QString("%1%2").arg(DISK).arg(diskNo),
                                       QString("/data%1").arg(diskNo),
                                       5.0);

        m_diskPages.append(diskPage);
        m_baseConfStack->insertWidget(insertRow, diskPage);

        // 新增后自动选中该磁盘页（像网卡一样的体验）
        if (insertRow >= 0 && insertRow < ui->listwidget_base_config->count())
        {
            ui->listwidget_base_config->setCurrentRow(insertRow);
            auto lwItem = ui->listwidget_base_config->item(insertRow);
            if (lwItem)
            {
                // 注意：不要直接调用 onItemClicked（其依赖 sender()），否则 sender() 为空会导致崩溃
                m_baseConfStack->setCurrentIndex(insertRow);
                auto gi = qobject_cast<GuideItem *>(ui->listwidget_base_config->itemWidget(lwItem));
                foreach (GuideItem *baseItem, m_baseItems)
                {
                    baseItem->setSelected(baseItem == gi);
                }
            }
        }
        break;
    }
    default:
        break;
    }
}

void ContainerSetting::onDelItem()
{
    GuideItem *guideItem = qobject_cast<GuideItem *>(sender());
    QString itemText = guideItem ? guideItem->getItemText() : "";
    if (itemText == DISK && m_type == CONTAINER_SETTING_TYPE_CONTAINER_EDIT && !isOfflineContainerStatus(m_containerStatus))
    {
        MessageDialog::message(windowTitle(),
                               tr("Operation not allowed"),
                               tr("Creating or modifying disks requires the container to be offline."),
                               ":/images/error.svg",
                               MessageDialog::StandardButton::Ok);
        return;
    }
    QString title = (itemText == DISK) ? tr("Delete Disk") : tr("Delete Network card");
    QString msg = (itemText == DISK) ? tr("Are you sure you want to delete the disk?") : tr("Are you sure you want to delete the network card?");
    auto ret = MessageDialog::message(title,
                                      msg,
                                      tr("It can't be recovered after deletion.Are you sure you want to continue?"),
                                      ":/images/warning.svg",
                                      MessageDialog::StandardButton::Yes | MessageDialog::StandardButton::Cancel);
    if (ret == MessageDialog::StandardButton::Yes)
    {
        int row = 0;
        while (row < ui->listwidget_base_config->count())
        {
            QListWidgetItem *item = ui->listwidget_base_config->item(row);
            if (ui->listwidget_base_config->itemWidget(item) == guideItem)
            {
                if (itemText == DISK && row == firstBaseItemIndex(DISK))
                {
                    // 防御性保护：根磁盘不允许删除（理论上不会显示删除按钮）。
                    MessageDialog::message(windowTitle(),
                                           tr("Operation not allowed"),
                                           tr("Root disk cannot be deleted."),
                                           ":/images/error.svg",
                                           MessageDialog::StandardButton::Ok);
                    return;
                }
                deleteItem(itemText, row);
                updateRemovableItem(itemText);
                break;
            }
            row++;
        }
    }
}

void ContainerSetting::onConfirm()
{
    auto networkAccessCtlPage = qobject_cast<NetworkAccessCtlTab *>(m_securityConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_NETWORK_ACCESS_CONTROL));
    if (networkAccessCtlPage && networkAccessCtlPage->checkAccessIpValid())
    {
        MessageDialog::message(windowTitle(),
                               tr("Input error"),
                               tr("Invalid address exists in the network address of network access control."),
                               ":/images/error.svg",
                               MessageDialog::StandardButton::Ok);
        return;
    }

    switch (m_type)
    {
    case CONTAINER_SETTING_TYPE_CONTAINER_CREATE:
    case CONTAINER_SETTING_TYPE_CONTAINER_CREATE_FROM_TEMPLATE:
        createContainer();
        break;
    case CONTAINER_SETTING_TYPE_CONTAINER_EDIT:
        updateContainer();
        break;
    case CONTAINER_SETTING_TYPE_TEMPLATE_CREATE:
        createTemplate();
        break;
    case CONTAINER_SETTING_TYPE_TEMPLATE_EDIT:
        updateTemplate();
        break;
    case CONTAINER_SETTING_TYPE_CONTAINER_GENERATE_TEMPLATE:
        createTemplate();
        break;
    default:
        break;
    }
}

bool ContainerSetting::shouldRefreshImageOnNodeChange() const
{
    return m_type == CONTAINER_SETTING_TYPE_CONTAINER_CREATE ||
           m_type == CONTAINER_SETTING_TYPE_TEMPLATE_CREATE ||
           m_type == CONTAINER_SETTING_TYPE_CONTAINER_CREATE_FROM_TEMPLATE;
}

void ContainerSetting::refreshImageListForCurrentNode()
{
    if (!shouldRefreshImageOnNodeChange())
    {
        return;
    }

    const int nodeId = ui->cb_node->currentData().toInt();
    if (nodeId <= 0)
    {
        return;
    }

    Image::getInstance().listImage(m_objId, nodeId);
    KLOG_DEBUG() << "Refresh image list for node id:" << nodeId;
}

void ContainerSetting::onNodeSelectedChanged(int index)
{
    if (index < 0)
    {
        return;
    }

    const int nodeId = ui->cb_node->itemData(index).toInt();
    refreshImageListForCurrentNode();

    if (!m_nodeTotalCPU.contains(nodeId) || !m_nodeTotalMemory.contains(nodeId))
    {
        KLOG_WARNING() << "Ignore node selection without resource info, node id:" << nodeId;
        return;
    }

    // 更新网络列表
    setNodeNetworkList(nodeId);

    // 更新cpu最大值
    auto cpuPage = qobject_cast<CPUConfTab *>(m_baseConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_CPU));
    cpuPage->setTotalCPU(m_nodeTotalCPU.value(nodeId));

    // 设置节点内存总数
    auto memoryPage = qobject_cast<MemoryConfTab *>(m_baseConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_MEMORY));
    memoryPage->setTotalMemory(m_nodeTotalMemory.value(nodeId));

    // 更新IPC列表
    auto ipcPage = qobject_cast<IPCTab *>(m_advancedConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_IPC));
    ipcPage->update(nodeId);

    if (m_type == CONTAINER_SETTING_TYPE_CONTAINER_CREATE || 
        m_type == CONTAINER_SETTING_TYPE_TEMPLATE_CREATE)
    {
        Image::getInstance().listImage(m_objId, nodeId);
        KLOG_WARNING() << "node selected, and list images";
    }
}

void ContainerSetting::onTempSelectedChanged(QString newStr)
{
    int index = ui->cb_template->findText(newStr);
    auto templateId = ui->cb_template->itemData(index).toInt();

    getTemplateInspect(templateId);

    QPair<int, QString> templateInfo = m_templateMap.value(templateId);
    qint64 nodeId = templateInfo.first;
    ui->cb_node->setCurrentIndex(ui->cb_node->findData(nodeId));
}

void ContainerSetting::updateSecurityPages(int level)
{
    auto startStopCtlPage = qobject_cast<StartStopControlTab *>(m_securityConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_START_STOP_CONTROL));
    auto networkAccessCtlPage = qobject_cast<NetworkAccessCtlTab *>(m_securityConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_NETWORK_ACCESS_CONTROL));

    if (!startStopCtlPage || !networkAccessCtlPage)
        return;

    KLOG_DEBUG() << "update container security page, new level:" << level;
    switch (level)
    {
    case LEVEL_NUM_1:
    case LEVEL_NUM_2:
        startStopCtlPage->setStartStopEnabled(true);
        networkAccessCtlPage->enforceNetworkAccessOpen(true);
        break;
    case LEVEL_NUM_3:
    case LEVEL_NUM_4:
        // 设置无法操作启停控制界面
        startStopCtlPage->setStartStopEnabled(false);
        // 强制网络访问控制必须打开
        networkAccessCtlPage->enforceNetworkAccessOpen(true);
        break;
    case LEVEL_NUM_5:
        startStopCtlPage->setStartStopEnabled(true);
        // 关闭网络访问控制
        networkAccessCtlPage->closeNetworkAccess(true);
    default:
        startStopCtlPage->setStartStopEnabled(true);
        networkAccessCtlPage->enforceNetworkAccessOpen(false);
        break;
    }
}

void ContainerSetting::getCreateContainerResult(QString objId, const QPair<grpc::Status, container::CreateReply> &reply)
{
    if (m_objId != objId)
        return;

    ui->btn_confirm->setEnabled(true);

    if (reply.first.ok())
    {
        emit sigUpdateContainer();
        close();

        MessageDialog::message(tr("Create Container"),
                               tr("Operation succeeded!"),
                               tr("Create container succeeded!"),
                               ":/images/success.svg",
                               MessageDialog::StandardButton::Ok);
    }
    else
    {
        KLOG_WARNING() << "Create container failed!" << QString::fromStdString(reply.first.error_message());
        MessageDialog::message(tr("Create Container"),
                               tr("Create container failed!"),
                               tr("Error: ") + reply.first.error_message().data(),
                               ":/images/error.svg",
                               MessageDialog::StandardButton::Ok);
    }
}

void ContainerSetting::getContainerInspectResult(QString objId, const QPair<grpc::Status, container::InspectReply> &reply)
{
    if (m_objId != objId)
        return;

    if (!reply.first.ok())
    {
        KLOG_WARNING() << "Get container inspect result faild:" << reply.first.error_message().data();
        ui->cb_image->setCurrentIndex(-1);
        ui->cb_node->setCurrentIndex(-1);
        MessageDialog::message(tr("Edit Container"),
                               tr("Get container infomation failed!"),
                               reply.first.error_message().data(),
                               ":/images/error.svg",
                               MessageDialog::StandardButton::Ok);
        close();
        return;
    }

    // init ui
    auto info = reply.second.configs();
    m_containerStatus = QString::fromStdString(info.status());
    bool offline = isOfflineContainerStatus(m_containerStatus);

    // 名字
    showLongText(ui->lineEdit_name, info.name().data());
    KLOG_DEBUG() << "Container name:" << info.name().data();

    // 主机名
    showLongText(ui->lineEdit_host_name, info.hostname().data());
    KLOG_DEBUG() << "Container hostname:" << info.hostname().data();

    // 描述
    if (!QString::fromStdString(info.desc().data()).isEmpty())
    {
        showLongText(ui->lineEdit_describe, info.desc().data());
    }
    else
        ui->lineEdit_describe->setText(tr("none"));
    // 镜像
    auto image = info.image().data();
    KLOG_DEBUG() << "Container image: " << image;
    // 处理删除镜像后，通过ImageList接口获取不到该镜像，导致显示与实际不符合问题
    if (0 > ui->cb_image->findText(image))
    {
        ui->cb_image->addItem(image);
    }
    ui->cb_image->setCurrentText(image);
    // 节点
    ui->cb_node->setCurrentIndex(ui->cb_node->findData(m_nodeID));

    // network
    auto size = info.networks_size();
    KLOG_DEBUG() << "Network config size:" << size;
    for (int i = 0; i < size - 1; ++i)
    {
        // 创建侧边栏页stacked页，由于初始页面已经创建过一次，创建个数-1
        GuideItem *item = createGuideItem(ui->listwidget_base_config,
                                          NETWORK_CARD,
                                          GUIDE_ITEM_TYPE_NORMAL,
                                          ":/images/container-net-card.svg");
        m_baseItems.append(item);
        NetworkConfTab *networkConfTab = new NetworkConfTab(ui->tab_base_config);
        m_baseConfStack->addWidget(networkConfTab);
        m_netWorkPages.append(networkConfTab);
    }
    updateRemovableItem(NETWORK_CARD);

    // 更新网络页面信息
    QList<QString> networkList = m_networksMap.values(m_nodeID);
    for (int i = 0; i < size; i++)
    {
        auto networkConfig = info.networks(i);
        NetworkConfTab *networkPage = m_netWorkPages.at(i);
        if (m_type == CONTAINER_SETTING_TYPE_CONTAINER_GENERATE_TEMPLATE)
            networkConfig.set_ip_address("");
        networkPage->setNetworkInfo(&networkConfig, networkList);  // 设置网卡列表和网卡信息
    }
    // cmd
    auto cmdPage = qobject_cast<CmdConfTab *>(m_advancedConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_ITEM_CMD));
    cmdPage->setCMDInfo(&info);

    // volume
    auto volumesPage = qobject_cast<VolumesConfTab *>(m_advancedConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_ITEM_VOLUMES));
    volumesPage->setVolumeInfo(&info);

    // env
    auto envPage = qobject_cast<EnvsConfTab *>(m_advancedConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_ITEM_ENVS));
    envPage->setEnvInfo(&info);

    // 过检需要，在编辑容器时，通过获取配置文件值来决定是否可以修改环境变量和共享目录的值
    if (m_type == CONTAINER_SETTING_TYPE_CONTAINER_EDIT)
    {
        volumesPage->setDisabled(!m_volumesEditable);
        envPage->setDisabled(!m_envEditable);
    }

    // high-availability
    auto highAvailabilityPage = qobject_cast<HighAvailabilityTab *>(m_advancedConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_HIGH_AVAILABILITY));
    auto policy = info.restart_policy();
    highAvailabilityPage->setRestartPolicy(&policy);

    auto miskConfig = info.misc_config();
    highAvailabilityPage->setAppHighAvailPolicy(&miskConfig);

    // ipc
    auto ipcPage = qobject_cast<IPCTab *>(m_advancedConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_IPC));
    auto ipc = info.ipcname();
    ipcPage->setIPC(m_nodeID, ipc.data());

    auto limit = info.resource_limit();
    // cpu
    auto cpuPage = qobject_cast<CPUConfTab *>(m_baseConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_CPU));
    cpuPage->setCPUInfo(&limit);

    // memory
    auto memoryPage = qobject_cast<MemoryConfTab *>(m_baseConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_MEMORY));
    memoryPage->setMemoryInfo(&limit);

    // disk
    auto diskPage = qobject_cast<DiskConfTab *>(m_baseConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_DISK));
    diskPage->setSpeed(&limit);
    // 设置磁盘大小限制
    diskPage->setDiskLimit(&limit);
    // 根磁盘：容器在线时容量不可调整
    diskPage->setDiskLimitEditable(offline);

    // extra disks
    // 清理已存在的额外磁盘页（保留根盘页）
    while (m_diskPages.size() > 1)
    {
        auto page = m_diskPages.takeLast();
        if (page)
        {
            int idx = m_baseConfStack->indexOf(page);
            if (idx >= 0)
            {
                // 同步删除侧边栏项
                QListWidgetItem *it = ui->listwidget_base_config->item(idx);
                if (it)
                {
                    ui->listwidget_base_config->takeItem(idx);
                    m_baseItems.removeAt(idx);
                }
                m_baseConfStack->removeWidget(page);
            }
            delete page;
        }
    }
    m_diskCount = 1;

    for (int i = 0; i < info.disks_size(); ++i)
    {
        auto d = info.disks(i);
        int insertRow = firstBaseItemIndex(NETWORK_CARD);
        if (insertRow < 0)
            insertRow = ui->listwidget_base_config->count();

        GuideItem *item = createGuideItemAt(ui->listwidget_base_config,
                                            insertRow,
                                            DISK,
                                            GUIDE_ITEM_TYPE_NORMAL,
                                            ":/images/container-disk.svg");
        m_baseItems.insert(insertRow, item);
        DiskConfTab *diskConfTab = new DiskConfTab(ui->tab_base_config, true);
        diskConfTab->setExtraDiskInfo(&d);
        // offline 仅控制名称/挂载/容量；读写限速运行中仍可编辑（见 DiskConfTab::setExtraDiskEditable）
        diskConfTab->setExtraDiskEditable(offline);
        m_diskPages.append(diskConfTab);
        m_baseConfStack->insertWidget(insertRow, diskConfTab);
    }
    updateRemovableItem(DISK);

    // security
    auto securityCfg = info.security_config();

    auto fileProtectPage = qobject_cast<SecurityListTab *>(m_securityConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_FILE_PROTECT));
    fileProtectPage->setSecurityListInfo(&securityCfg);

    auto processProtectPage = qobject_cast<SecurityListTab *>(m_securityConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_PROCESS_SECURITY));
    processProtectPage->setSecurityListInfo(&securityCfg);

    auto netProcessProtectPage = qobject_cast<SecurityListTab *>(m_securityConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_NETWORK_PROCESS_WHITE_LIST));
    netProcessProtectPage->setSecurityListInfo(&securityCfg);

    auto networkAccessCtlPage = qobject_cast<NetworkAccessCtlTab *>(m_securityConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_NETWORK_ACCESS_CONTROL));
    networkAccessCtlPage->setNetworkAccessInfo(&securityCfg);

    auto startStopCtlPage = qobject_cast<StartStopControlTab *>(m_securityConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_START_STOP_CONTROL));
    startStopCtlPage->setStartStopInfo(securityCfg.disable_cmd_operation());

    auto securityLevelTab = qobject_cast<SecurityLevelTab *>(m_securityConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_SECURITY_LEVEL));
    securityLevelTab->setSecurityInfo(securityCfg.security_level_template(), securityCfg.network_access_controll());
}

void ContainerSetting::getListImageFinishedResult(QString objId, const QPair<grpc::Status, image::ListReply> &reply)
{
    if (m_objId != objId) {
        KLOG_WARNING() << "m_objId:" << m_objId;
        KLOG_WARNING() << "objId:" << objId;
        return;
    }

    if (!reply.first.ok())
    {
        KLOG_WARNING() << "Get Image list result failed:" << reply.first.error_message().data();
        return;
    }

    QStringList imageList;
    for (auto info: reply.second.images())
    {
        QString imageName = QString::fromStdString(info.name());
        imageList.append(imageName);
    }

    QString currentImage = ui->cb_image->currentText();

    setImageList(imageList);
    int index = ui->cb_image->findText(currentImage);
    if (index >= 0)
    {
        ui->cb_image->setCurrentIndex(index);
    } 
    else if (imageList.size() > 0)
    {
        ui->cb_image->setCurrentIndex(0);
    }
}


void ContainerSetting::getUpdateContainerResult(QString objId, const QPair<grpc::Status, container::UpdateReply> &reply)
{
    if (m_objId != objId)
        return;

    if (reply.first.ok())
    {
        sigUpdateContainer();
        close();

        MessageDialog::message(tr("Update Container"),
                               tr("Operation succeeded!"),
                               tr("Update container success!"),
                               ":/images/success.svg",
                               MessageDialog::StandardButton::Ok);
    }
    else
    {
        MessageDialog::message(tr("Update Container"),
                               tr("Update container failed!"),
                               tr("Error: %1").arg(reply.first.error_message().data()),
                               ":/images/error.svg",
                               MessageDialog::StandardButton::Ok);
    }
}

void ContainerSetting::getInspectTemplateFinishResult(QString objId, const QPair<grpc::Status, container::InspectTemplateReply> &reply)
{
    if (m_objId != objId)
        return;

    if (!reply.first.ok())
    {
        KLOG_WARNING() << "Get container template result faild:" << reply.first.error_message().data();
        ui->cb_image->setCurrentIndex(-1);
        ui->cb_node->setCurrentIndex(-1);

        MessageDialog::message(tr("Edit Container"),
                               tr("Get template infomation failed!"),
                               reply.first.error_message().data(),
                               ":/images/error.svg",
                               MessageDialog::StandardButton::Ok);
        close();
        return;
    }

    // init ui
    int nodeID = reply.second.data().node_id();
    KLOG_DEBUG() << "Template node id: " << nodeID;

    auto info = reply.second.data().conf();

    // 名字
    ui->lineEdit_name->setText(info.name().data());
    ui->lineEdit_name->setCursorPosition(0);
    // 主机名
    ui->lineEdit_host_name->setText(info.hostname().data());
    ui->lineEdit_host_name->setCursorPosition(0);
    // 描述
    if (!QString::fromStdString(info.desc().data()).isEmpty())
        ui->lineEdit_describe->setText(info.desc().data());
    else
        ui->lineEdit_describe->setText(tr("none"));
    ui->lineEdit_describe->setCursorPosition(0);
    // 节点
    ui->cb_node->setCurrentIndex(ui->cb_node->findData(nodeID));
    // 镜像
    KLOG_DEBUG() << "Template image: " << QString::fromStdString(info.image());
    // 处理删除镜像后，通过ImageList接口获取不到该镜像，导致显示与实际不符合问题
    if (0 > ui->cb_image->findText(info.image().data()))
    {
        ui->cb_image->addItem(info.image().data());
    }
    ui->cb_image->setCurrentText(QString::fromStdString(info.image()));

    // volume
    auto volumesPage = qobject_cast<VolumesConfTab *>(m_advancedConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_ITEM_VOLUMES));
    volumesPage->setVolumeInfo(&info);

    // network
    auto size = info.networks_size();
    KLOG_DEBUG() << "Network config size:" << size;
    if (size > m_netWorkPages.size())
    {
        for (int i = 0; i < (size - m_netWorkPages.size()); ++i)
        {
            // 创建网卡tab页，由于初始页面已经创建过一次，创建个数 - m_netWorkPages.size()
            GuideItem *item = createGuideItem(ui->listwidget_base_config,
                                              NETWORK_CARD,
                                              GUIDE_ITEM_TYPE_NORMAL,
                                              ":/images/container-net-card.svg");
            m_baseItems.append(item);
            NetworkConfTab *networkConfTab = new NetworkConfTab(ui->tab_base_config);
            m_baseConfStack->addWidget(networkConfTab);
            m_netWorkPages.append(networkConfTab);
        }
    }
    else if (size < m_netWorkPages.size())
    {
        // 删除页面上多余的网卡tab页
        int row = 0;
        int count = m_netWorkPages.size() - size;
        while (row < ui->listwidget_base_config->count() && m_netWorkCount > 1 && count > 0)
        {
            QListWidgetItem *item = ui->listwidget_base_config->item(row);
            GuideItem *guidItem = qobject_cast<GuideItem *>(ui->listwidget_base_config->itemWidget(item));
            if (guidItem->getItemText() == NETWORK_CARD)
            {
                deleteItem(NETWORK_CARD, row);
                count--;
            }
            row++;
        }
    }

    updateRemovableItem(NETWORK_CARD);
    // 更新网络页面信息
    QList<QString> networkList = m_networksMap.values(nodeID);
    for (int i = 0; i < size; i++)
    {
        auto networkConfig = info.networks(i);
        NetworkConfTab *networkPage = m_netWorkPages.at(i);
        networkPage->setNetworkInfo(&networkConfig, networkList);  // 设置网卡列表和网卡信息
    }

    // env
    auto envPage = qobject_cast<EnvsConfTab *>(m_advancedConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_ITEM_ENVS));
    envPage->setEnvInfo(&info);
    // cmd
    auto cmdPage = qobject_cast<CmdConfTab *>(m_advancedConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_ITEM_CMD));
    cmdPage->setCMDInfo(&info);
    // high-availability
    auto highAvailabilityPage = qobject_cast<HighAvailabilityTab *>(m_advancedConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_HIGH_AVAILABILITY));
    auto policy = info.restart_policy();
    highAvailabilityPage->setRestartPolicy(&policy);

    auto miskConfig = info.misc_config();
    highAvailabilityPage->setAppHighAvailPolicy(&miskConfig);

    // ipc
    auto ipcPage = qobject_cast<IPCTab *>(m_advancedConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_IPC));
    auto ipc = info.ipcname();
    ipcPage->setIPC(nodeID, ipc.data());

    auto limit = info.resource_limit();
    // cpu
    auto cpuPage = qobject_cast<CPUConfTab *>(m_baseConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_CPU));
    cpuPage->setCPUInfo(&limit);

    // memory
    auto memoryPage = qobject_cast<MemoryConfTab *>(m_baseConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_MEMORY));
    memoryPage->setMemoryInfo(&limit);

    // disk
    auto diskPage = qobject_cast<DiskConfTab *>(m_baseConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_DISK));
    diskPage->setSpeed(&limit);
    // 设置磁盘大小限制
    diskPage->setDiskLimit(&limit);

    // extra disks (template)
    while (m_diskPages.size() > 1)
    {
        auto page = m_diskPages.takeLast();
        if (page)
        {
            int idx = m_baseConfStack->indexOf(page);
            if (idx >= 0)
            {
                QListWidgetItem *it = ui->listwidget_base_config->item(idx);
                if (it)
                {
                    ui->listwidget_base_config->takeItem(idx);
                    m_baseItems.removeAt(idx);
                }
                m_baseConfStack->removeWidget(page);
            }
            delete page;
        }
    }
    m_diskCount = 1;

    for (int i = 0; i < info.disks_size(); ++i)
    {
        auto d = info.disks(i);
        int insertRow = firstBaseItemIndex(NETWORK_CARD);
        if (insertRow < 0)
            insertRow = ui->listwidget_base_config->count();

        GuideItem *item = createGuideItemAt(ui->listwidget_base_config,
                                            insertRow,
                                            DISK,
                                            GUIDE_ITEM_TYPE_NORMAL,
                                            ":/images/container-disk.svg");
        m_baseItems.insert(insertRow, item);
        DiskConfTab *diskConfTab = new DiskConfTab(ui->tab_base_config, true);
        diskConfTab->setExtraDiskInfo(&d);
        diskConfTab->setExtraDiskEditable(true);
        m_diskPages.append(diskConfTab);
        m_baseConfStack->insertWidget(insertRow, diskConfTab);
    }
    updateRemovableItem(DISK);

    // security
    auto securityCfg = info.security_config();

    auto fileProtectPage = qobject_cast<SecurityListTab *>(m_securityConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_FILE_PROTECT));
    fileProtectPage->setSecurityListInfo(&securityCfg);

    auto processProtectPage = qobject_cast<SecurityListTab *>(m_securityConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_PROCESS_SECURITY));
    processProtectPage->setSecurityListInfo(&securityCfg);

    auto netProcessProtectPage = qobject_cast<SecurityListTab *>(m_securityConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_NETWORK_PROCESS_WHITE_LIST));
    netProcessProtectPage->setSecurityListInfo(&securityCfg);

    auto networkAccessCtlPage = qobject_cast<NetworkAccessCtlTab *>(m_securityConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_NETWORK_ACCESS_CONTROL));
    networkAccessCtlPage->setNetworkAccessInfo(&securityCfg);

    auto startStopCtlPage = qobject_cast<StartStopControlTab *>(m_securityConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_START_STOP_CONTROL));
    startStopCtlPage->setStartStopInfo(securityCfg.disable_cmd_operation());

    auto securityLevelTab = qobject_cast<SecurityLevelTab *>(m_securityConfStack->widget(TAB_CONFIG_GUIDE_ITEM_TYPE_SECURITY_LEVEL));
    securityLevelTab->setSecurityInfo(securityCfg.security_level_template(), securityCfg.network_access_controll());
}

void ContainerSetting::getCreateTemplateFinishResult(QString objId, const QPair<grpc::Status, container::CreateTemplateReply> &reply)
{
    if (m_objId != objId)
        return;

    if (reply.first.ok())
    {
        if (m_type == CONTAINER_SETTING_TYPE_CONTAINER_GENERATE_TEMPLATE)
            NotificationManager::sendNotify(tr("Create template successful!"), tr("You can see it in container template page."));
        emit sigUpdateTemplate();
        close();
    }
    else
    {
        MessageDialog::message(tr("Create template"),
                               tr("Create template failed!"),
                               tr("error: %1").arg(reply.first.error_message().data()),
                               ":/images/error.svg",
                               MessageDialog::StandardButton::Ok);
    }
}

void ContainerSetting::getUpdateTemplateFinishedResult(QString objId, const QPair<grpc::Status, container::UpdateTemplateReply> &reply)
{
    if (m_objId != objId)
        return;

    if (reply.first.ok())
    {
        emit sigUpdateTemplate();
        close();

        MessageDialog::message(tr("Update template"),
                               tr("Operation succeeded!"),
                               tr("Update template succeeded!"),
                               ":/images/success.svg",
                               MessageDialog::StandardButton::Ok);
    }
    else
    {
        MessageDialog::message(tr("Update template"),
                               tr("Update template failed!"),
                               tr("error: %1").arg(reply.first.error_message().data()),
                               ":/images/error.svg",
                               MessageDialog::StandardButton::Ok);
    }
}

int ContainerSetting::popupAuthDialog()
{
    auto authDialog = new AuthorizationDialog(this);
    QString user;
    UserConfiguration::getInstance().readConfig(CONFIG_SETTING_TYPE_LOGIN, GROUP_CURRENT_USER, USERNAME, user);
    authDialog->setUserName(user);
    auto ret = authDialog->exec();

    return ret;
}
