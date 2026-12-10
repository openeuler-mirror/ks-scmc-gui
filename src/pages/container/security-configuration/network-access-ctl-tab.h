/**
 * @file          /ks-scmc-gui/src/pages/container/security-configuration/network-access-ctl-tab.h
 * @brief
 * @author        yuanxing <yuanxing@kylinos.com>
 * @copyright (c) 2022 KylinSec. All rights reserved.
 */
#ifndef NETWORKACCESSCTLTAB_H
#define NETWORKACCESSCTLTAB_H

#include <QListWidget>
#include <QRadioButton>
#include <QTextBrowser>
#include <QVBoxLayout>
#include <QWidget>
#include "proto/container.grpc.pb.h"

class NetworkAccessItem;
class NetworkAccessCtlTab : public QWidget
{
    Q_OBJECT
public:
    explicit NetworkAccessCtlTab(QWidget *parent = nullptr);
    ~NetworkAccessCtlTab();
    void setNetworkAccessInfo(container::SecurityConfig *securityCfg);
    void getNetworkAccessInfo(container::SecurityConfig *securityCfg);

    void enforceNetworkAccessOpen(bool mustOpen);
    void closeNetworkAccess(bool isClose);
    bool checkAccessIpValid() const;

private slots:
    NetworkAccessItem *createItem(int index = -1);
    void addItem();
    void deleteItem();
    void popuoFuncDesc();

private:
    void initUI();

private:
    QListWidget *m_listWidget;
    QWidget *m_funcDesc;
    QRadioButton *m_btnOpen;
    QRadioButton *m_btnClose;
    bool m_isEnable;
};

#endif  // NETWORKACCESSCTLTAB_H
