/**
 * @file          /ks-scmc-gui/src/pages/container/container-manager/container-list-page.h
 * @brief
 * @author        yuanxing <yuanxing@kylinos.com>
 * @copyright (c) 2022 KylinSec. All rights reserved.
 */
#ifndef CONTAINERLISTPAGE_H
#define CONTAINERLISTPAGE_H

#include <QAction>
#include <QMap>
#include <QMenu>
#include <QStandardItemModel>
#include <QString>
#include <QWidget>
#include "base/interface/container.h"
#include "base/interface/image.h"
#include "base/interface/network.h"
#include "base/interface/node.h"
#include "container/container-setting.h"
#include "table-page.h"

class ContainerSetting;
class MonitorDialog;
class ContainerAppDialog;
class ContainerListPage : public TablePage
{
    Q_OBJECT

public:
    explicit ContainerListPage(QWidget *parent = nullptr);
    ~ContainerListPage();
    void updateInfo(QString keyword = "");  // 刷新表格
    void setNodeID(qint64 nodeID);

protected:
    void showEvent(QShowEvent *event);
    void hideEvent(QHideEvent *event);

private slots:
    void onBtnRun();
    void onBtnRun(QModelIndex index);
    void onBtnStop();
    void onBtnStop(QModelIndex index);
    void onBtnRestart();
    void onBtnRestart(QModelIndex index);
    void onBtnDelete();
    void onActCreate();
    void onActCopyConfig();
    void onActGenerateTemp(QModelIndex index);
    void onActUpdateImage(QModelIndex index);

    void onApp(int row);
    void onMonitor(int row);
    void onEdit(int row);
    void onTerminal(int row);

    void onItemClicked(const QModelIndex &index);
    void onItemEntered(const QModelIndex &index);

    void getNetworkListResult(const QString objId, const QPair<grpc::Status, network::ListReply> &reply);
    void getNodeListResult(QString objId, const QPair<grpc::Status, node::ListReply> &);
    void getListImageFinishedResult(QString objId, const QPair<grpc::Status, image::ListReply> &);

    void getContainerListResult(const QString objId, const QPair<grpc::Status, container::ListReply> &);
    void getContainerStartResult(const QString objId, const QPair<grpc::Status, container::StartReply> &);
    void getContainerStopResult(const QString objId, const QPair<grpc::Status, container::StopReply> &);
    void getContainerRestartResult(const QString objId, const QPair<grpc::Status, container::RestartReply> &);
    void getContainerRemoveResult(const QString objId, const QPair<grpc::Status, container::RemoveReply> &);

    void getListTemplateFinishResult(const QString objId, const QPair<grpc::Status, container::ListTemplateReply> &reply);

    void updateContainerVersionFinished(const QString objId, const QPair<grpc::Status, container::UpdateContainerVersionReply> &);

    void onAppRun();
    void onAppStop();
    void onAppRestart();

signals:
    void sigContainerNameClicked(QMap<QString, QVariant> infoMap);

private:
    void initButtons();
    void initTable();
    void initConnect();
    void operateContainer(ContainerSettingType type, int row = -1);
    void getTemplateList();
    void getCheckedItemsId(QMap<int64_t, QStringList> &ids);
    void getItemId(int row, QMap<int64_t, QStringList> &ids);
    void updateBatchOpButtonsFromSelection(bool hasRunningCtn);
    bool isContainerAppOnline(const QMap<QString, QVariant> &info);
    bool findFirstAppOnlineContainer(const QList<QMap<QString, QVariant>> &rows, QString *nameOut);
    bool findFirstAppOfflineContainer(const QList<QMap<QString, QVariant>> &rows, QString *nameOut);
    void getContainerList();
    void getNetworkInfo(int64_t node_id);
    void getNodeInfo();
    void getImageInfo();
    void refresh(const QString keyword = "", bool clear = false);
    int popupAuthDialog();

    /** 列表批量 /app.sh 图形会话的 PID 缓存（与 ContainerAppPage detached 逻辑一致，使用虚拟 appId 写入配置） */
    void hydrateAppScriptDetachedFromConfig(qint64 nodeId, const QString &containerId);
    /** GUI 本地 /app.sh 图形会话是否仍存活（detached PID） */
    bool isListAppScriptGraphicRunning(qint64 nodeId, const QString &containerId);
    bool trySkipIfAppScriptGraphicRunning(qint64 nodeId, const QString &containerId, const QString &containerName);
    void saveAppScriptDetachedPid(qint64 nodeId, const QString &containerId, qint64 pid);
    void removeAppScriptDetachedPid(qint64 nodeId, const QString &containerId);
    /** 先内存后配置查找列表页 /app.sh 图形会话 PID，找到返回 true 并写入 pid（可为 0） */
    bool lookupAppScriptDetachedPid(qint64 nodeId, const QString &containerId, qint64 *pidOut);
    /** 停止单个容器的列表 /app.sh 图形会话（同 onAppStop 单行）；计数指针可为 nullptr */
    void stopOneAppScriptGraphicSession(qint64 nodeId, const QString &containerId, const QString &containerName,
                                        int *killedCount, int *manualCloseCount, int *missingPidCount);

private:
    QString m_objId;
    int m_nodeId;
    QMenu *m_createMenu;
    QMenu *m_moreMenu;
    QAction *m_createFromTemplateAct;
    QMap<int, QPushButton *> m_batchOpBtnMap;
    QAction *m_actAppRun;
    QAction *m_actAppStop;
    QAction *m_actAppRestart;
    ContainerSetting *m_containerSetting;
    MonitorDialog *m_monitor;
    QTimer *m_timer;
    QMap<QString, QPair<QString, QString>> m_statusMap;
    QMultiMap<int, QPair<int, QString>> m_templateMap;  // templateId nodeId,template name
    QMultiMap<int, QString> m_networksMap;
    QMap<int, NodeInfo *> m_nodeInfoMap;
    QStringList m_imageInfos;
    /** key: nodeId|containerId */
    QMap<QString, qint64> m_listAppScriptDetachedPids;
};

#endif  // CONTAINERLISTPAGE_H
