/**
 * @file          /ks-scmc-gui/src/pages/container/base-configuration/network-conf-tab.cpp
 * @brief
 * @author        yuanxing <yuanxing@kylinos.com>
 * @copyright (c) 2022 KylinSec. All rights reserved.
 */
#include "network-conf-tab.h"
#include <kiran-log/qt5-log-i.h>
#include <QDoubleValidator>
#include <QFile>
#include <QProcess>
#include <QRegExpValidator>
#include <QStandardPaths>
#include <QtGlobal>
#include "ui_network-conf-tab.h"

namespace
{
/** 目标系统默认提供 arping；优先 PATH，其次 /usr/sbin，最后回退为程序名由 shell 解析 */
QString arpingExecutable()
{
    const QString fromPath = QStandardPaths::findExecutable(QStringLiteral("arping"));
    if (!fromPath.isEmpty())
        return fromPath;
    const QString sbin = QStringLiteral("/usr/sbin/arping");
    if (QFile::exists(sbin))
        return sbin;
    return QStringLiteral("arping");
}

QString ipv4OutboundIfaceLinux(const QString &destIp)
{
    QProcess p;
    p.start(QStringLiteral("/bin/sh"),
            QStringList() << QStringLiteral("-c")
                            << QStringLiteral("ip -4 route get \"%1\" 2>/dev/null | awk '{for(i=1;i<=NF;i++) if($i==\"dev\"){print $(i+1); exit}}'")
                                    .arg(destIp));
    p.waitForFinished(3000);
    if (p.exitStatus() != QProcess::NormalExit)
        return QString();
    return QString::fromUtf8(p.readAllStandardOutput()).trimmed();
}
}  // namespace
NetworkConfTab::NetworkConfTab(QWidget *parent) : QWidget(parent),
                                                  ui(new Ui::NetworkConfTab),
                                                  m_virtNetwork(""),
                                                  m_initialIp(""),
                                                  m_initialInterface("")
{
    ui->setupUi(this);
    initUI();
}

NetworkConfTab::~NetworkConfTab()
{
    delete ui;
}
// 创建容器、模板使用
void NetworkConfTab::getNetworkInfo(container::ContainerConfigs *cntrCfg)
{
    auto cfg = cntrCfg->add_networks();
    QString str = ui->cb_virt_networkcard->currentText();
    const QString networkSplitStr = " (" + tr("Subnet");
    QString name = str.split(networkSplitStr).first();  // 网卡名
    auto inputIp = ui->lineEdit_ip->getIpAddress();

    cfg->set_interface(name.toStdString());

    std::string ip = ui->lineEdit_ip->isValidIp(inputIp) ? inputIp.toStdString() : "";
    cfg->set_ip_address(ip);

    // 获取下行流量限制（下载速度）
    QString downloadSpeed = ui->download_speed_edit->text().trimmed();
    bool ok = false;
    double netRbw = downloadSpeed.toDouble(&ok);
    if (ok && netRbw > 0)
    {
        cfg->set_net_rbw(netRbw);
    } else {
        cfg->set_net_rbw(0);
    }

    // 获取上行流量限制（上传速度）
    QString uploadSpeed = ui->upload_speed_edit->text().trimmed();
    ok = false;
    double netWbw = uploadSpeed.toDouble(&ok);
    if (ok && netWbw > 0)
    {
        cfg->set_net_wbw(netWbw);
    } else {
        cfg->set_net_wbw(0);
    }

    KLOG_INFO() << "Set network interface to backed:" << name << ip.data() 
                << "net_rbw:" << netRbw << "net_wbw:" << netWbw;
}

// 更新容器、模板使用
void NetworkConfTab::getNetworkInfo(container::UpdateRequest *req)
{
    auto cfg = req->add_networks();
    QString str = ui->cb_virt_networkcard->currentText();
    const QString networkSplitStr = " (" + tr("Subnet");
    QString name = str.split(networkSplitStr).first();  // 网卡名
    auto inputIp = ui->lineEdit_ip->getIpAddress();

    cfg->set_interface(name.toStdString());

    std::string ip = ui->lineEdit_ip->isValidIp(inputIp) ? inputIp.toStdString() : "";
    cfg->set_ip_address(ip);

    // 获取下行流量限制（下载速度）
    QString downloadSpeed = ui->download_speed_edit->text().trimmed();
    bool ok = false;
    double netRbw = downloadSpeed.toDouble(&ok);
    if (ok && netRbw > 0)
    {
        cfg->set_net_rbw(netRbw);
    } else {
        cfg->set_net_rbw(0);
    }

    // 获取上行流量限制（上传速度）
    QString uploadSpeed = ui->upload_speed_edit->text().trimmed();
    ok = false;
    double netWbw = uploadSpeed.toDouble(&ok);
    if (ok && netWbw > 0)
    {
        cfg->set_net_wbw(netWbw);
    } else {
        cfg->set_net_wbw(0);
    }

    KLOG_INFO() << "Set network interface to backed:" << name << ip.data() 
                << "net_rbw:" << netRbw << "net_wbw:" << netWbw;
}

// 更新容器,更新模板 时设置界面初始值
void NetworkConfTab::setNetworkInfo(container::NetworkConfig *networkCfg, QList<QString> networkList)
{
    KLOG_DEBUG() << "Set network info:"
                 << "name:" << networkCfg->interface().data()
                 << "ip:" << networkCfg->ip_address().data()
                 << "mac:" << networkCfg->mac_address().data();
    KLOG_DEBUG() << "All network list:" << networkList;
    auto name = networkCfg->interface().data();
    m_initialInterface = QString::fromStdString(name);
    m_initialIp = QString::fromStdString(networkCfg->ip_address().data());

    ui->cb_virt_networkcard->clear();
    ui->cb_virt_networkcard->addItems(QStringList(networkList));
    setVirtNetwork(name);

    KLOG_INFO() << "Set ip to ui:" << QString::fromStdString(networkCfg->ip_address().data());
    ui->lineEdit_ip->setIp(QString::fromStdString(networkCfg->ip_address().data()));

    // 设置下行流量限制（下载速度）
    if (networkCfg->net_rbw() > 0)
    {
        ui->download_speed_edit->setText(QString::number(networkCfg->net_rbw()));
    }
    else
    {        
        ui->download_speed_edit->setText("0");
    }

    // 设置上行流量限制（上传速度）
    if (networkCfg->net_wbw() > 0)
    {
        ui->upload_speed_edit->setText(QString::number(networkCfg->net_wbw()));
    }
    else
    {
        ui->upload_speed_edit->setText("0");
    }
}

void NetworkConfTab::setVirtNetwork(QString virtNetwork)
{
    if (!virtNetwork.isEmpty())
    {
        int count = ui->cb_virt_networkcard->count();
        const QString networkSplitStr = " (" + tr("Subnet");
        for (int i = 0; i < count; ++i)
        {
            QString text = ui->cb_virt_networkcard->itemText(i);
            // 网卡名可以以" ("结尾
            if (text.split(networkSplitStr).first() == QString(virtNetwork))
            {
                ui->cb_virt_networkcard->setCurrentIndex(i);
                KLOG_DEBUG() << "Found virt network:" << virtNetwork;
                break;
            }
        }
    }
    else
        ui->cb_virt_networkcard->setCurrentIndex(0);
}

// 初始化网卡页面信息
void NetworkConfTab::initVirtNetworkInfo(QList<QString> networks)
{
    ui->cb_virt_networkcard->clear();
    ui->cb_virt_networkcard->addItems(QStringList(networks));
    ui->lineEdit_ip->clear();
    ui->download_speed_edit->setText("0");
    ui->upload_speed_edit->setText("0");
    m_initialIp.clear();
    m_initialInterface.clear();
}

QString NetworkConfTab::staticIpv4Text() const
{
    return ui->lineEdit_ip->getIpAddress();
}

bool NetworkConfTab::hasRequiredStaticIpv4ForSecureContainer(QString &errMsg) const
{
    const QString ip = staticIpv4Text();
    if (ip.contains(QLatin1Char('-')))
    {
        errMsg = tr("Please enter a full static IPv4 address for each virtual NIC (no empty octets).");
        return false;
    }
    if (!ui->lineEdit_ip->isValidIp(ip))
    {
        errMsg = tr("Invalid IPv4 address.");
        return false;
    }
    return true;
}

bool NetworkConfTab::probeStaticIpv4ArpConflict(QString &detailOut) const
{
    detailOut.clear();
#ifdef Q_OS_WIN
    return true;
#else
    const QString ip = staticIpv4Text();
    if (!m_initialIp.isEmpty() && ip == m_initialIp &&
        !m_initialInterface.isEmpty() && currentInterfaceName() == m_initialInterface)
    {
        // Edit scenario: unchanged IP on same NIC is owned by current container itself.
        return true;
    }
    const QString arpingBin = arpingExecutable();
    const QString iface = ipv4OutboundIfaceLinux(ip);
    if (iface.isEmpty())
    {
        detailOut = tr("Could not resolve outbound interface for this IP (ip route failed). Check host routing.");
        return false;
    }

    QProcess proc;
    proc.start(arpingBin,
               QStringList() << QStringLiteral("-q") << QStringLiteral("-f") << QStringLiteral("-c") << QStringLiteral("2")
                               << QStringLiteral("-w") << QStringLiteral("3") << QStringLiteral("-I") << iface << ip);
    if (!proc.waitForFinished(8000))
    {
        proc.kill();
        detailOut = tr("ARP probe timed out.");
        return false;
    }
    // arping -f: exit 0 when a reply is received (address in use on segment)
    if (proc.exitCode() == 0)
    {
        detailOut = tr("容器IP冲突，请重新输入");
        return false;
    }
    return true;
#endif
}

QString NetworkConfTab::currentInterfaceName() const
{
    const QString str = ui->cb_virt_networkcard->currentText();
    const QString networkSplitStr = " (" + tr("Subnet");
    return str.split(networkSplitStr).first();
}

void NetworkConfTab::initUI()
{
    ui->lineEdit_ip->setStyleSheet("QToolTip{"
                                   "background-color: rgb(255,255,255);"
                                   "color:#000000;"
                                   "border-radius: 6px;"
                                   "border:0px solid rgb(0,0,0);"
                                   "outline:none; "
                                   "min-height:30px;"
                                   "}");

    QDoubleValidator *downloadValidator = new QDoubleValidator(0.0, 999999.99, 2, this);
    downloadValidator->setNotation(QDoubleValidator::StandardNotation);
    ui->download_speed_edit->setValidator(downloadValidator);

    QDoubleValidator *uploadValidator = new QDoubleValidator(0.0, 999999.99, 2, this);
    uploadValidator->setNotation(QDoubleValidator::StandardNotation);
    ui->upload_speed_edit->setValidator(uploadValidator);
    ui->download_speed_edit->setTextMargins(10, 0, 0, 0);    
    ui->upload_speed_edit->setTextMargins(10, 0, 0, 0);
    
}
