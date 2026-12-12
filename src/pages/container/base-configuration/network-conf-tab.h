/**
 * @file          /ks-scmc-gui/src/pages/container/base-configuration/network-conf-tab.h
 * @brief         
 * @author        yuanxing <yuanxing@kylinos.com>
 * @copyright (c) 2022 KylinSec. All rights reserved.
 */
#ifndef NETWORKCONFTAB_H
#define NETWORKCONFTAB_H

#include <QWidget>
#include "proto/container.grpc.pb.h"
namespace Ui
{
class NetworkConfTab;
}

class NetworkConfTab : public QWidget
{
    Q_OBJECT

public:
    explicit NetworkConfTab(QWidget *parent = nullptr);
    ~NetworkConfTab();
    //void getNetworkInfo(container::CreateRequest *req);
    void getNetworkInfo(container::ContainerConfigs *cntrCfg);
    void getNetworkInfo(container::UpdateRequest *req);
    void setNetworkInfo(container::NetworkConfig *networkCfg, QList<QString> networkList);
    void initVirtNetworkInfo(QList<QString> networks);

    /** 当前界面填写的 IPv4 文本（与下发一致，未填完整时可能含 '-'） */
    QString staticIpv4Text() const;
    /** 创建安全容器时：必须为完整合法 IPv4 */
    bool hasRequiredStaticIpv4ForSecureContainer(QString &errMsg) const;
    /** 使用 arping 探测网段内是否已有主机占用该 IP（非 Windows）。成功返回 true 表示未检测到冲突 */
    bool probeStaticIpv4ArpConflict(QString &detailOut) const;

private:
    void setVirtNetwork(QString virtNetwork);
    QString currentInterfaceName() const;

private:
    void initUI();

private:
    Ui::NetworkConfTab *ui;
    QString m_virtNetwork;
    QString m_initialIp;
    QString m_initialInterface;
};

#endif  // NETWORKCONFTAB_H
