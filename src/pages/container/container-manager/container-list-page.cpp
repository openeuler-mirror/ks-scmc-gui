
/**
 * @file          /ks-scmc-gui/src/pages/container/container-manager/container-list-page.cpp
 * @brief
 * @author        yuanxing <yuanxing@kylinos.com>
 * @copyright (c) 2022 KylinSec. All rights reserved.
 */
#include <kiran-log/qt5-log-i.h>
#include <QApplication>
#include <QComboBox>
#include <QDateTime>
#include <QDesktopWidget>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QProcess>
#include <QStandardItem>
#include <QTimer>
#include <QPointer>
#include "def.h"

#include "authorization-dialog.h"
#include "common/message-dialog.h"
#include "common/monitor-dialog.h"
#include "container-app-page.h"
#include "container-list-page.h"
#include "container-update-image.h"
#include "load-configuration.h"
#include "notification-manager.h"

#define CONTAINER_STATUS_RUNNING "running"
#define CONTAINRT_STATUS_CREATED "created"
#define CONTAINER_STATUS_EXITED "exited"
#define CONTAINRT_STATUS_DEAD "dead"
#define CONTAINRT_STATUS_PAUSED "paused"
#define CONTAINRT_STATUS_REMOVING "removing"
#define CONTAINRT_STATUS_RESTARTING "restarting"
#define CONTAINER_STATUS_MAINTENANCE "maintenance"
#define CONTAINER_APP_STATUS_DUTY QObject::tr("duty")
#define CONTAINER_APP_STATUS_STANDBY QObject::tr("standby")
#define CONTAINER_APP_STATUS_OFFLINE QObject::tr("offline")

#define TIMEOUT 5000
using namespace grpc;

namespace
{
/** 列表页「默认 /app.sh」图形会话在 detached_pids 中的虚拟 appId，避免与容器内已配置应用 ID 冲突 */
constexpr qint64 kListPageAppScriptVirtualAppId = -10001;

static QString shellSingleQuoted(const QString &s)
{
    QString escaped = s;
    escaped.replace(QLatin1Char('\''), QStringLiteral("'\\''"));
    return QLatin1Char('\'') + escaped + QLatin1Char('\'');
}

/** 与 LoadConfiguration 中 mate-terminal / konsole 模板一致，仅设置窗口标题 */
static QString withContainerTerminalTitle(const QString &cmd, const QString &nodeAddr, const QString &containerName)
{
    const QString trimmed = cmd.trimmed();
    const QString titleArg = shellSingleQuoted(QStringLiteral("ks-scmc-%1-%2").arg(nodeAddr, containerName));
    static const QString mate = QStringLiteral("mate-terminal");
    static const QString konsole = QStringLiteral("konsole");
    if (trimmed.startsWith(mate))
        return mate + QStringLiteral(" --title=") + titleArg + QLatin1Char(' ') + trimmed.mid(mate.size()).trimmed();
    if (trimmed.startsWith(konsole))
        return konsole + QStringLiteral(" -p tabtitle=") + titleArg + QLatin1Char(' ') + trimmed.mid(konsole.size()).trimmed();
    return cmd;
}

bool findFirstRunningContainer(const QList<QMap<QString, QVariant>> &rows, QString *nameOut)
{
    for (const auto &info : rows)
    {
        if (info.value(CONTAINER_STATUS).toString() == QLatin1String(CONTAINER_STATUS_RUNNING))
        {
            if (nameOut)
                *nameOut = info.value(CONTAINER_NAME).toString();
            return true;
        }
    }
    return false;
}

bool findFirstNonRunningContainer(const QList<QMap<QString, QVariant>> &rows, QString *nameOut)
{
    for (const auto &info : rows)
    {
        if (info.value(CONTAINER_STATUS).toString() != QLatin1String(CONTAINER_STATUS_RUNNING))
        {
            if (nameOut)
                *nameOut = info.value(CONTAINER_NAME).toString();
            return true;
        }
    }
    return false;
}

}  // namespace

ContainerListPage::ContainerListPage(QWidget *parent)
    : TablePage(parent),
      m_createFromTemplateAct(nullptr),
      m_actAppRun(nullptr),
      m_actAppStop(nullptr),
      m_actAppRestart(nullptr),
      m_containerSetting(nullptr),
      m_monitor(nullptr),
      m_timer(nullptr)
{
    m_objId = Container::generateId(this);
    m_nodeId = -1;
    initButtons();
    // 初始化表格
    initTable();
    initConnect();

    // TODO:以后在多处调用的maskwidget情况下，在updateInfo中调用该函数
    // setMaskParent(this);

    m_statusMap.insert(CONTAINER_STATUS_RUNNING, QPair<QString, QString>(tr("Online"), "#00921b"));
    m_statusMap.insert(CONTAINRT_STATUS_CREATED, QPair<QString, QString>(tr("Created"), "#00921b"));
    m_statusMap.insert(CONTAINER_STATUS_EXITED, QPair<QString, QString>(tr("Offline"), "#d30000"));
    m_statusMap.insert(CONTAINRT_STATUS_DEAD, QPair<QString, QString>(tr("Dead"), "#d30000"));
    m_statusMap.insert(CONTAINRT_STATUS_PAUSED, QPair<QString, QString>(tr("Paused"), "#d30000"));
    m_statusMap.insert(CONTAINRT_STATUS_REMOVING, QPair<QString, QString>(tr("Removing"), "#d30000"));
    m_statusMap.insert(CONTAINRT_STATUS_RESTARTING, QPair<QString, QString>(tr("Restarting"), "#F57900"));
    m_statusMap.insert(CONTAINER_STATUS_MAINTENANCE, QPair<QString, QString>(tr("In maintenance"), "#F57900"));
    m_statusMap.insert(CONTAINER_APP_STATUS_DUTY, QPair<QString, QString>(CONTAINER_APP_STATUS_DUTY, "#00921b"));
    m_statusMap.insert(CONTAINER_APP_STATUS_STANDBY, QPair<QString, QString>(CONTAINER_APP_STATUS_STANDBY, "#F57900"));
    m_statusMap.insert(CONTAINER_APP_STATUS_OFFLINE, QPair<QString, QString>(CONTAINER_APP_STATUS_OFFLINE, "#d30000"));

    m_timer = new QTimer(this);
    connect(m_timer, &QTimer::timeout, [this]
            { 
                //仅重新获取容器信息，保留搜索状态
                getContainerList(); });

    connect(this, &ContainerListPage::sigTerminal, this, &ContainerListPage::onTerminal);
}

ContainerListPage::~ContainerListPage()
{
    if (m_containerSetting)
    {
        delete m_containerSetting;
        m_containerSetting = nullptr;
    }
    if (m_monitor)
    {
        delete m_monitor;
        m_monitor = nullptr;
    }
    qDeleteAll(m_batchOpBtnMap);
}

void ContainerListPage::onBtnRun()
{
    QList<QMap<QString, QVariant>> rows = getCheckedItemInfo(1);
    QString runningName;
    if (findFirstRunningContainer(rows, &runningName))
    {
        MessageDialog::message(tr("Start Container"),
                               tr("Start container failed!"),
                               tr("Container \"%1\" is already online.").arg(runningName),
                               ":/images/error.svg",
                               MessageDialog::StandardButton::Ok);
        return;
    }

    for (const auto &info : rows)
    {
        if (info.value(CONTAINER_STATUS).toString() == QLatin1String(CONTAINER_STATUS_MAINTENANCE))
        {
            MessageDialog::message(tr("Start Container"),
                                   tr("Start container failed!"),
                                   tr("One or more selected containers are in maintenance and cannot be started.\n"
                                      "Please wait until maintenance is completed, or deselect those containers and try again."),
                                   ":/images/error.svg",
                                   MessageDialog::StandardButton::Ok);
            return;
        }
    }

    QMap<int64_t, QStringList> ids;
    getCheckedItemsId(ids);
    if (!ids.empty())
    {
        setBusy(true);
        Container::getInstance().startContainer(m_objId, ids);
    }
}

void ContainerListPage::onBtnRun(QModelIndex index)
{
    auto item = getItem(index.row(), 1);
    QMap<QString, QVariant> idMap = item->data().value<QMap<QString, QVariant>>();
    if (idMap.value(CONTAINER_STATUS).toString() == QLatin1String(CONTAINER_STATUS_MAINTENANCE))
    {
        MessageDialog::message(tr("Start Container"),
                               tr("Start container failed!"),
                               tr("Container \"%1\" is in maintenance and cannot be started.").arg(idMap.value(CONTAINER_NAME).toString()),
                               ":/images/error.svg",
                               MessageDialog::StandardButton::Ok);
        return;
    }

    QMap<int64_t, QStringList> ids;
    getItemId(index.row(), ids);
    setBusy(true);
    Container::getInstance().startContainer(m_objId, ids);
}

void ContainerListPage::onBtnStop()
{
    QList<QMap<QString, QVariant>> rows = getCheckedItemInfo(1);
    QString offlineName;
    if (findFirstNonRunningContainer(rows, &offlineName))
    {
        MessageDialog::message(tr("Stop Container"),
                               tr("Stop container failed!"),
                               tr("Container \"%1\" is already offline.").arg(offlineName),
                               ":/images/error.svg",
                               MessageDialog::StandardButton::Ok);
        return;
    }

    QMap<int64_t, QStringList> ids;
    getCheckedItemsId(ids);
    if (!ids.empty())
    {
        setBusy(true);
        Container::getInstance().stopContainer(m_objId, ids);
    }
}

void ContainerListPage::onBtnStop(QModelIndex index)
{
    QMap<int64_t, QStringList> ids;
    getItemId(index.row(), ids);
    setBusy(true);
    Container::getInstance().stopContainer(m_objId, ids);
}

void ContainerListPage::onBtnRestart()
{
    QList<QMap<QString, QVariant>> rows = getCheckedItemInfo(1);
    QString offlineName;
    if (findFirstNonRunningContainer(rows, &offlineName))
    {
        MessageDialog::message(tr("Restart Container"),
                               tr("Restart container failed!"),
                               tr("Container \"%1\" is already offline.").arg(offlineName),
                               ":/images/error.svg",
                               MessageDialog::StandardButton::Ok);
        return;
    }

    QMap<int64_t, QStringList> ids;
    getCheckedItemsId(ids);
    if (!ids.empty())
    {
        setBusy(true);
        Container::getInstance().restartContainer(m_objId, ids);
    }
}

void ContainerListPage::onAppRun()
{
    QList<QMap<QString, QVariant>> rows = getCheckedItemInfo(1);
    if (rows.isEmpty())
    {
        MessageDialog::message(tr("Run Graphic Session"),
                               tr("Please select at least one container."),
                               QString(),
                               ":/images/error.svg",
                               MessageDialog::StandardButton::Ok);
        return;
    }

    QString appOnlineName;
    if (findFirstAppOnlineContainer(rows, &appOnlineName))
    {
        MessageDialog::message(tr("Run Graphic Session"),
                               tr("Run graphic session failed!"),
                               tr("Container application \"%1\" is already online.").arg(appOnlineName),
                               ":/images/error.svg",
                               MessageDialog::StandardButton::Ok);
        return;
    }

    const QString appScript = QStringLiteral("/app.sh");

    int notRunningCount = 0;
    QString firstNotRunningName;
    int noAppScriptCount = 0;
    QString firstNoAppScriptName;
    for (const auto &info : rows)
    {
        const QString containerName = info.value(CONTAINER_NAME).toString();
        if (info.value(CONTAINER_STATUS).toString() != QLatin1String(CONTAINER_STATUS_RUNNING))
        {
            KLOG_WARNING() << "Skip graphic /app.sh run, container not running:" << containerName;
            ++notRunningCount;
            if (firstNotRunningName.isEmpty())
                firstNotRunningName = containerName;
            continue;
        }

        const qint64 nodeId = info.value(NODE_ID).toLongLong();
        const QString containerId = info.value(CONTAINER_ID).toString();
        if (!Container::getInstance().checkAppScriptAvailable(nodeId, containerId))
        {
            KLOG_WARNING() << containerName << " is not configured with the container application correctly /app.sh";
            ++noAppScriptCount;
            if (firstNoAppScriptName.isEmpty())
                firstNoAppScriptName = containerName;
        }
    }

    if (notRunningCount > 0)
    {
        const QString message = notRunningCount == 1
                                    ? tr("%1 container is not running.").arg(firstNotRunningName)
                                    : tr("%1 container(s) are not running.").arg(notRunningCount);
        MessageDialog::message(tr("Run Graphic Session"),
                               message,
                               QString(),
                               ":/images/warning.svg",
                               MessageDialog::StandardButton::Ok);
        return;
    }

    if (noAppScriptCount > 0)
    {
        const QString message = noAppScriptCount == 1
                                    ? tr("%1 container is not configured with the container application correctly.")
                                          .arg(firstNoAppScriptName)
                                    : tr("%1 container(s) are not configured with an executable /app.sh.")
                                          .arg(noAppScriptCount);
        MessageDialog::message(tr("Run Graphic Session"),
                               message,
                               QString(),
                               ":/images/warning.svg",
                               MessageDialog::StandardButton::Ok);
        return;
    }

    int okCount = 0;
    int alreadyRunningCount = 0;
    for (const auto &info : rows)
    {
        const qint64 nodeId = info.value(NODE_ID).toLongLong();
        const QString containerId = info.value(CONTAINER_ID).toString();
        const QString nodeAddr = info.value(NODE_ADDRESS).toString();
        const QString containerName = info.value(CONTAINER_NAME).toString();

        if (trySkipIfAppScriptGraphicRunning(nodeId, containerId, containerName))
        {
            ++alreadyRunningCount;
            continue;
        }

        int sshPort = 0;
        if (LoadConfiguration::loadCachedNodeSshPort(nodeId, nodeAddr, &sshPort) != LoadConfiguration::NodeSshPortResolveOk)
        {
            KLOG_WARNING() << "Skip graphic session, SSH port resolve failed for container:" << containerName;
            continue;
        }
        qint64 pid = 0;
        if (LoadConfiguration::Instance().startDetachedGraphicApp(nodeAddr, containerName, appScript, &pid, sshPort))
        {
            saveAppScriptDetachedPid(nodeId, containerId, pid);
            ++okCount;
        }
        else
            KLOG_ERROR() << "Failed to start graphic session for container:" << containerName;
    }

    if (okCount > 0)
    {
        KLOG_DEBUG() << "Started graphic session for " << okCount << " container(s).";
        bool hasRunningCtn = false;
        for (const auto &info : rows)
        {
            if (info.value(CONTAINER_STATUS).toString() == QLatin1String(CONTAINER_STATUS_RUNNING))
                hasRunningCtn = true;
        }
        updateBatchOpButtonsFromSelection(hasRunningCtn);
    }
    else if (alreadyRunningCount > 0)
    {
        MessageDialog::message(tr("Run Graphic Session"),
                               tr("%1 container(s) already have an active graphic session.").arg(alreadyRunningCount),
                               QString(),
                               ":/images/warning.svg",
                               MessageDialog::StandardButton::Ok);
    }
    else
    {
        MessageDialog::message(tr("Run Graphic Session"),
                               tr("No session started."),
                               tr("Choose running containers to start the graphic session."),
                               ":/images/error.svg",
                               MessageDialog::StandardButton::Ok);
    }
}

void ContainerListPage::hydrateAppScriptDetachedFromConfig(qint64 nodeId, const QString &containerId)
{
    const QString key = detachedPidMemoryCacheKey(nodeId, containerId);
    if (m_listAppScriptDetachedPids.contains(key))
        return;
    qint64 pid = 0;
    if (LoadConfiguration::Instance().tryGetDetachedPid(nodeId, containerId.toStdString(), kListPageAppScriptVirtualAppId, &pid))
        m_listAppScriptDetachedPids[key] = pid;
}

bool ContainerListPage::isListAppScriptGraphicRunning(qint64 nodeId, const QString &containerId)
{
    hydrateAppScriptDetachedFromConfig(nodeId, containerId);
    const QString key = detachedPidMemoryCacheKey(nodeId, containerId);
    if (!m_listAppScriptDetachedPids.contains(key))
        return false;

    const qint64 pid = m_listAppScriptDetachedPids[key];
    if (pid > 0)
    {
        QProcess checkProcess;
        checkProcess.start(QStringLiteral("kill"), QStringList() << QStringLiteral("-0") << QString::number(pid));
        checkProcess.waitForFinished();
        if (checkProcess.exitCode() == 0)
            return true;
        removeAppScriptDetachedPid(nodeId, containerId);
        return false;
    }

    return true;
}

bool ContainerListPage::trySkipIfAppScriptGraphicRunning(qint64 nodeId, const QString &containerId, const QString & /*containerName*/)
{
    return isListAppScriptGraphicRunning(nodeId, containerId);
}

void ContainerListPage::saveAppScriptDetachedPid(qint64 nodeId, const QString &containerId, qint64 pid)
{
    const QString key = detachedPidMemoryCacheKey(nodeId, containerId);
    m_listAppScriptDetachedPids[key] = pid;
    LoadConfiguration::Instance().saveDetachedPid(nodeId, containerId.toStdString(), kListPageAppScriptVirtualAppId, pid);
}

void ContainerListPage::removeAppScriptDetachedPid(qint64 nodeId, const QString &containerId)
{
    const QString key = detachedPidMemoryCacheKey(nodeId, containerId);
    m_listAppScriptDetachedPids.remove(key);
    LoadConfiguration::Instance().removeDetachedPid(nodeId, containerId.toStdString(), kListPageAppScriptVirtualAppId);
}

bool ContainerListPage::lookupAppScriptDetachedPid(qint64 nodeId, const QString &containerId, qint64 *pidOut)
{
    const QString key = detachedPidMemoryCacheKey(nodeId, containerId);
    if (m_listAppScriptDetachedPids.contains(key))
    {
        if (pidOut)
            *pidOut = m_listAppScriptDetachedPids.value(key);
        return true;
    }
    qint64 pid = 0;
    if (LoadConfiguration::Instance().tryGetDetachedPid(nodeId, containerId.toStdString(), kListPageAppScriptVirtualAppId, &pid))
    {
        if (pidOut)
            *pidOut = pid;
        return true;
    }
    return false;
}

void ContainerListPage::stopOneAppScriptGraphicSession(qint64 nodeId, const QString &containerId, const QString &containerName,
                                                       int *killedCount, int *manualCloseCount, int *missingPidCount)
{
    qint64 pid = 0;
    if (!lookupAppScriptDetachedPid(nodeId, containerId, &pid))
    {
        if (missingPidCount)
            ++*missingPidCount;
        KLOG_WARNING() << "No cached or stored graphic session PID for container:" << containerName;
        return;
    }

    if (pid > 0)
    {
        QProcess killProcess;
        killProcess.start(QStringLiteral("kill"), QStringList() << QString::number(pid));
        killProcess.waitForFinished();
        removeAppScriptDetachedPid(nodeId, containerId);
        if (killedCount)
            ++*killedCount;
        KLOG_DEBUG() << "Stopped graphic session PID" << pid << "for container:" << containerName;
    }
    else
    {
        removeAppScriptDetachedPid(nodeId, containerId);
        if (manualCloseCount)
            ++*manualCloseCount;
        NotificationManager::sendNotify(
            tr("Cannot stop graphic session for container(%1) automatically. Please close the terminal window manually.")
                .arg(containerName),
            "");
    }
}

void ContainerListPage::onAppStop()
{
    QList<QMap<QString, QVariant>> rows = getCheckedItemInfo(1);
    if (rows.isEmpty())
    {
        MessageDialog::message(tr("Stop Graphic Session"),
                               tr("Please select at least one container."),
                               QString(),
                               ":/images/error.svg",
                               MessageDialog::StandardButton::Ok);
        return;
    }

    QString appOfflineName;
    if (findFirstAppOfflineContainer(rows, &appOfflineName))
    {
        MessageDialog::message(tr("Stop Graphic Session"),
                               tr("Stop graphic session failed!"),
                               tr("Container \"%1\" is already offline.").arg(appOfflineName),
                               ":/images/error.svg",
                               MessageDialog::StandardButton::Ok);
        return;
    }

    int killedCount = 0;
    int manualCloseCount = 0;
    int missingPidCount = 0;

    for (const auto &info : rows)
    {
        const qint64 nodeId = info.value(NODE_ID).toLongLong();
        const QString containerId = info.value(CONTAINER_ID).toString();
        const QString containerName = info.value(CONTAINER_NAME).toString();
        stopOneAppScriptGraphicSession(nodeId, containerId, containerName, &killedCount, &manualCloseCount, &missingPidCount);
    }

    if (killedCount > 0)
    {
        KLOG_DEBUG() << "Stopped graphic session for " << killedCount << " container(s).";
        bool hasRunningCtn = false;
        for (const auto &info : rows)
        {
            if (info.value(CONTAINER_STATUS).toString() == QLatin1String(CONTAINER_STATUS_RUNNING))
                hasRunningCtn = true;
        }
        updateBatchOpButtonsFromSelection(hasRunningCtn);
    }
    else if (missingPidCount > 0 && manualCloseCount == 0)
    {
        MessageDialog::message(tr("Stop Graphic Session"),
                               tr("No graphic session PID found for selected container(s). Nothing to stop."),
                               QString(),
                               ":/images/error.svg",
                               MessageDialog::StandardButton::Ok);
    }
}

void ContainerListPage::onAppRestart()
{
    QList<QMap<QString, QVariant>> rows = getCheckedItemInfo(1);
    if (rows.isEmpty())
    {
        MessageDialog::message(tr("Restart Graphic Session"),
                               tr("Please select at least one container."),
                               QString(),
                               ":/images/error.svg",
                               MessageDialog::StandardButton::Ok);
        return;
    }

    QString appOfflineName;
    if (findFirstAppOfflineContainer(rows, &appOfflineName))
    {
        MessageDialog::message(tr("Restart Graphic Session"),
                               tr("Restart graphic session failed!"),
                               tr("Container \"%1\" is already offline.").arg(appOfflineName),
                               ":/images/error.svg",
                               MessageDialog::StandardButton::Ok);
        return;
    }

    const QString appScript = QStringLiteral("/app.sh");
    int restartedCount = 0;
    int startFailedCount = 0;
    int skipNotRunningCount = 0;
    int skipNoAppScriptCount = 0;

    for (const auto &info : rows)
    {
        const qint64 nodeId = info.value(NODE_ID).toLongLong();
        const QString containerId = info.value(CONTAINER_ID).toString();
        const QString containerName = info.value(CONTAINER_NAME).toString();
        const QString nodeAddr = info.value(NODE_ADDRESS).toString();

        stopOneAppScriptGraphicSession(nodeId, containerId, containerName, nullptr, nullptr, nullptr);

        if (info.value(CONTAINER_STATUS).toString() != QLatin1String(CONTAINER_STATUS_RUNNING))
        {
            ++skipNotRunningCount;
            KLOG_WARNING() << "Skip graphic /app.sh restart, container not running:" << containerName;
            continue;
        }
        if (!Container::getInstance().checkAppScriptAvailable(nodeId, containerId))
        {
            KLOG_WARNING() << containerName << " 容器未正确配置容器应用 /app.sh";
            ++skipNoAppScriptCount;
            continue;
        }
        if (trySkipIfAppScriptGraphicRunning(nodeId, containerId, containerName))
            continue;

        int sshPort = 0;
        if (LoadConfiguration::loadCachedNodeSshPort(nodeId, nodeAddr, &sshPort) != LoadConfiguration::NodeSshPortResolveOk)
        {
            KLOG_WARNING() << "Skip graphic restart, SSH port resolve failed for container:" << containerName;
            ++startFailedCount;
            continue;
        }
        qint64 pid = 0;
        if (LoadConfiguration::Instance().startDetachedGraphicApp(nodeAddr, containerName, appScript, &pid, sshPort))
        {
            saveAppScriptDetachedPid(nodeId, containerId, pid);
            ++restartedCount;
        }
        else
        {
            ++startFailedCount;
            KLOG_ERROR() << "Failed to restart graphic session for container:" << containerName;
        }
    }

    if (restartedCount > 0)
    {
        KLOG_DEBUG() << "StartedRestarted graphic session for " << restartedCount << "container(s).";
        bool hasRunningCtn = false;
        for (const auto &info : rows)
        {
            if (info.value(CONTAINER_STATUS).toString() == QLatin1String(CONTAINER_STATUS_RUNNING))
                hasRunningCtn = true;
        }
        updateBatchOpButtonsFromSelection(hasRunningCtn);
    }
    else if (startFailedCount > 0)
    {
        MessageDialog::message(tr("Restart Graphic Session"),
                               tr("Failed to restart graphic session for some container(s)."),
                               QString(),
                               ":/images/error.svg",
                               MessageDialog::StandardButton::Ok);
    }
    else if (skipNotRunningCount > 0 || skipNoAppScriptCount > 0)
    {
        QString detail;
        if (skipNoAppScriptCount > 0)
            detail = tr("%1 container(s) are not configured with an executable /app.sh.").arg(skipNoAppScriptCount);
        else
            detail = tr("Select running containers to restart the graphic session.");
        MessageDialog::message(tr("Restart Graphic Session"),
                               tr("No graphic session restarted."),
                               detail,
                               ":/images/error.svg",
                               MessageDialog::StandardButton::Ok);
    }
    else
    {
        MessageDialog::message(tr("Restart Graphic Session"),
                               tr("No graphic session restarted."),
                               QString(),
                               ":/images/error.svg",
                               MessageDialog::StandardButton::Ok);
    }
}

void ContainerListPage::onBtnRestart(QModelIndex index)
{
    QMap<int64_t, QStringList> ids;
    getItemId(index.row(), ids);
    setBusy(true);
    Container::getInstance().restartContainer(m_objId, ids);
}

void ContainerListPage::onBtnDelete()
{
    QMap<int64_t, QStringList> ids;
    getCheckedItemsId(ids);
    if (!ids.empty())
    {
        auto ret = MessageDialog::message(tr("Delete Container"),
                                          tr("Are you sure you want to delete the container?"),
                                          tr("It can't be recovered after deletion.Are you sure you want to continue?"),
                                          ":/images/warning.svg",
                                          MessageDialog::StandardButton::Yes | MessageDialog::StandardButton::Cancel);
        if (ret == MessageDialog::StandardButton::Yes)
        {
            if (popupAuthDialog() == QDialog::Accepted)
            {
                setBusy(true);
                Container::getInstance().removeContainer(m_objId, ids);
            }
        }
    }
}

void ContainerListPage::onActCreate()
{
    operateContainer(CONTAINER_SETTING_TYPE_CONTAINER_CREATE);
}

void ContainerListPage::onActCopyConfig()
{
    operateContainer(CONTAINER_SETTING_TYPE_CONTAINER_CREATE_FROM_TEMPLATE);
}

void ContainerListPage::onActGenerateTemp(QModelIndex index)
{
    operateContainer(CONTAINER_SETTING_TYPE_CONTAINER_GENERATE_TEMPLATE, index.row());
}

void ContainerListPage::onActUpdateImage(QModelIndex index)
{
    auto item = getItem(index.row(), 1);
    QMap<QString, QVariant> idMap = item->data().value<QMap<QString, QVariant>>();

    auto nodeId = idMap.value(NODE_ID).toInt();
    auto containerID = idMap.value(CONTAINER_ID).toString();
    auto containerName = idMap.value(CONTAINER_NAME).toString();
    auto image = idMap.value(CONTAINER_IMAGE).toString();

    auto dialog = new ContainerUpdateImage(this);
    dialog->setTitle(tr("Update Image Version"));
    dialog->setContainerInfo(containerID, containerName);
    dialog->setImageInfo(image, m_imageInfos);

    int screenNum = QApplication::desktop()->screenNumber(QCursor::pos());
    QRect screenGeometry = QApplication::desktop()->screenGeometry(screenNum);
    dialog->move(screenGeometry.x() + (screenGeometry.width() - dialog->width()) / 2,
                 screenGeometry.y() + (screenGeometry.height() - dialog->height()) / 2);
    dialog->show();

    connect(dialog, &ContainerUpdateImage::updateImage, [=]()
            {
                QString imageName, imageVersion;
                dialog->getImageInfo(imageName, imageVersion);
                auto containerID = dialog->getContainerID();

                // 若用户修改镜像版本，则调用后台更新接口
                if (imageVersion.compare(image.split(":")[1]) != 0)
                {
                    KLOG_DEBUG() << "Update container:" << containerID <<"image version to " << imageVersion;
                    Container::getInstance().updateContainerVersion(m_objId, nodeId, containerID.toStdString(), imageName.toStdString(), imageVersion.toStdString());
                } 
                dialog->close(); });
}

void ContainerListPage::onApp(int row)
{
    auto item = getItem(row, 1);
    QMap<QString, QVariant> idMap = item->data().value<QMap<QString, QVariant>>();

    int nodeId = idMap.value(NODE_ID).toInt();
    std::string containerId = idMap.value(CONTAINER_ID).toString().toStdString();
    auto nodeAddr = idMap.value(NODE_ADDRESS).toString();
    QString containerName = idMap.value(CONTAINER_NAME).toString();
    KLOG_DEBUG() << "Get container app info of:"
                 << "node id:" << nodeId
                 << "container id:" << containerId.data()
                 << "node address:" << nodeAddr;

    static QMap<std::string, QPointer<ContainerAppDialog>> appDialogs;

    QPointer<ContainerAppDialog> appDialog = appDialogs[containerId];
    if (!appDialog)
    {
        ContainerAppDialog *dialog = new ContainerAppDialog(nodeId, nodeAddr, containerId, containerName, this);
        dialog->resize(QSize(1400, 832));
        appDialog = dialog;
        appDialogs[containerId] = appDialog;

        connect(dialog, &QWidget::destroyed, [containerId]() {
            appDialogs.remove(containerId);
        });
    }

    if (!appDialog) {
        KLOG_WARNING() << "ContainerAppDialog was destroyed before use";
        return;
    }

    QDesktopWidget *desktop = QApplication::desktop();
    if (!desktop) {
        KLOG_WARNING() << "QApplication::desktop() returned nullptr";
        appDialog->showNormal();
        appDialog->raise();
        appDialog->activateWindow();
        return;
    }

    int screenNum = desktop->screenNumber(QCursor::pos());
    QRect screenGeometry = desktop->screenGeometry(screenNum);
    if (screenGeometry.isValid()) {
        appDialog->move(screenGeometry.x() + (screenGeometry.width() - appDialog->width()) / 2,
                        screenGeometry.y() + (screenGeometry.height() - appDialog->height()) / 2);
    }
    // 最小化后再次点击：需 showNormal 解除最小化，并 raise/activate 才能回到前台
    appDialog->showNormal();
    appDialog->raise();
    appDialog->activateWindow();
}

void ContainerListPage::onMonitor(int row)
{
    auto item = getItem(row, 1);
    QMap<QString, QVariant> idMap = item->data().value<QMap<QString, QVariant>>();

    int nodeId = idMap.value(NODE_ID).toInt();
    std::string containerId = idMap.value(CONTAINER_ID).toString().toStdString();
    KLOG_DEBUG() << "Monitor of: "
                 << "node id:" << nodeId << "container id:" << containerId.data();

    if (!m_monitor)
    {
        m_monitor = new MonitorDialog(nodeId, containerId);
        m_monitor->resize(QSize(1650, 832));

        connect(m_monitor, &MonitorDialog::destroyed,
                [=]
                {
                    m_monitor->deleteLater();
                    m_monitor = nullptr;
                });
    }
    else
    {
        // 编辑配置后再次打开：须重新 MonitorHistory，否则 memory_limit 仍为首次 Inspect 结果
        m_monitor->refreshMonitor(nodeId, containerId);
    }

    QDesktopWidget *desktop = QApplication::desktop();
    if (desktop) {
        int screenNum = desktop->screenNumber(QCursor::pos());
        QRect screenGeometry = desktop->screenGeometry(screenNum);
        if (screenGeometry.isValid()) {
            m_monitor->move(screenGeometry.x() + (screenGeometry.width() - m_monitor->width()) / 2,
                            screenGeometry.y() + (screenGeometry.height() - m_monitor->height()) / 2);
        }
    }
    // 已存在时（含最小化后）再次点击：恢复并置前
    m_monitor->showNormal();
    m_monitor->raise();
    m_monitor->activateWindow();
}

void ContainerListPage::onEdit(int row)
{
    operateContainer(CONTAINER_SETTING_TYPE_CONTAINER_EDIT, row);
}

void ContainerListPage::onTerminal(int row)
{
    auto infoMap = getItem(row, 1)->data().value<QMap<QString, QVariant>>();
    auto nodeAddr = infoMap.value(NODE_ADDRESS).toString();
    auto containerName = infoMap.value(CONTAINER_NAME).toString();
    qint64 nodeId = infoMap.value(NODE_ID).toLongLong();
    //    auto cmd = QString("%1 \"ssh -Xt root@%2 CONTAINER_NAME=%3 bash --rcfile %4\"")
    //                   .arg(TERMINAL_CMD, nodeAddr, containerName, BASHRC_FILE);
    int sshPort = 0;
    const auto portRes = LoadConfiguration::loadCachedNodeSshPort(nodeId, nodeAddr, &sshPort);
    if (portRes != LoadConfiguration::NodeSshPortResolveOk)
    {
        if (portRes == LoadConfiguration::NodeSshPortResolveFetchFailed)
            MessageDialog::showInformation(tr("Open terminal failed"),
                                           tr("Failed to fetch SSH port from server."),
                                           QStringLiteral(":/images/error.svg"));
        else
            MessageDialog::showInformation(tr("Open terminal failed"),
                                           tr("Fetched SSH port is unreachable."),
                                           QStringLiteral(":/images/error.svg"));
        return;
    }

    auto cmd = withContainerTerminalTitle(
        LoadConfiguration::Instance().getTerminalConfig(nodeAddr, containerName, QString(), sshPort),
        nodeAddr, containerName);
    KLOG_DEBUG() << "Terminal command:" << LoadConfiguration::redactSshpassInCmdForLog(cmd);
    qint64 pid = 0;
    if (!QProcess::startDetached(QStringLiteral("/bin/sh"), QStringList() << QStringLiteral("-c") << cmd, QString(), &pid))
        KLOG_ERROR() << "Failed to start detached terminal for container:" << containerName;
}

void ContainerListPage::getContainerListResult(const QString objId, const QPair<grpc::Status, container::ListReply> &reply)
{
    if (m_objId != objId)
        return;

    setOpBtnEnabled(OPERATOR_BUTTON_TYPE_BATCH, false);

    if (!reply.first.ok())
    {
        if (PERMISSION_DENIED == reply.first.error_code())
            setOpBtnEnabled(OPERATOR_BUTTON_TYPE_SINGLE, true);
        else
        {
            setOpBtnEnabled(OPERATOR_BUTTON_TYPE_SINGLE, false);
            if (DEADLINE_EXCEEDED == reply.first.error_code())
            {
                setTips(tr("Response timeout!"));
            }
        }
        setHeaderCheckable(false);
        setTableDefaultContent("-");
        return;
    }

    QMap<int64_t, QStringList> ids;
    getCheckedItemsId(ids);

    clearTable();
    setOpBtnEnabled(OPERATOR_BUTTON_TYPE_SINGLE, true);
    int size = reply.second.containers_size();
    KLOG_DEBUG() << "Container size:" << size;
    if (size <= 0)
    {
        setHeaderCheckable(false);
        return;
    }
    setHeaderCheckable(true);
    int row = 0;
    QMap<QString, QVariant> infoMap;
    for (auto i : reply.second.containers())
    {
        qint64 nodeId = i.node_id();
        auto containerID = i.info().id().data();
        infoMap.insert(NODE_ID, nodeId);
        infoMap.insert(CONTAINER_ID, containerID);
        infoMap.insert(CONTAINER_NAME, i.info().name().data());
        infoMap.insert(CONTAINER_STATUS, i.info().state().data());
        infoMap.insert(NODE_ADDRESS, i.node_address().data());
        infoMap.insert(CONTAINER_IMAGE, i.info().image().data());
        const bool appRunning = isListAppScriptGraphicRunning(nodeId, containerID);
        infoMap.insert(CONTAINER_APP_IS_RUNNING, appRunning);

        QStandardItem *itemCheck = new QStandardItem();
        itemCheck->setCheckable(true);

        QStandardItem *itemName = new QStandardItem(i.info().name().data());
        itemName->setData(QVariant::fromValue(infoMap));
        itemName->setForeground(QBrush(QColor(46, 179, 255)));

        auto status = m_statusMap[i.info().state().data()];
        QStandardItem *itemStatus = new QStandardItem(status.first);
        itemStatus->setForeground(QBrush(QColor(status.second)));

        // 应用状态：GUI 本地 /app.sh 图形会话 detached PID 是否仍存活
        QString appStatusStr = tr("Offline");
        QString appStatusColor = "#d30000";
        if (appRunning)
        {
            appStatusStr = tr("Online");
            appStatusColor = "#00921b";
        }
        QStandardItem *itemAppStatus = new QStandardItem(appStatusStr);
        itemAppStatus->setForeground(QBrush(QColor(appStatusColor)));

        QStandardItem *itemImage = new QStandardItem(i.info().image().data());
        QStandardItem *itemNodeAddress = new QStandardItem(i.node_address().data());

        std::string strCpuPct = "0.0";
        std::string strMemPct = "0.00";
        std::string strDiskPct = "0";
        std::string strNetwork = "0.00/0.00";
        if (i.info().has_resource_stat())
        {
            if (i.info().resource_stat().has_cpu_stat())
            {
                char str[128]{};
                snprintf(str, sizeof(str), "%0.1f%%", i.info().resource_stat().cpu_stat().core_used());
                strCpuPct = std::string(str);
            }

            if (i.info().resource_stat().has_mem_stat())
            {
                char str[128]{};
                snprintf(str, sizeof(str), "%0.2f%%", i.info().resource_stat().mem_stat().percentage() * 100);
                strMemPct = std::string(str);
            }

            if (i.info().resource_stat().has_disk_stat())
            {
                char str[128]{};
                snprintf(str, sizeof(str), "%0.0f", i.info().resource_stat().disk_stat().used());
                strDiskPct = std::string(str);
            }

            if (i.info().resource_stat().has_net_stat())
            {
                char str[128]{};
                snprintf(str, sizeof(str), "%0.2f/%0.2f", i.info().resource_stat().net_stat().rx(),i.info().resource_stat().net_stat().tx());
                strNetwork = std::string(str);
            }
        }

        QString strOnline = "-";
        if (i.info().started() != 0)
        {
            auto dt = QDateTime::fromSecsSinceEpoch(i.info().started());
            strOnline = dt.toString("yyyy/MM/dd hh:mm:ss");
        }

        QStandardItem *itemCpu = new QStandardItem(strCpuPct.data());
        QStandardItem *itemMem = new QStandardItem(strMemPct.data());
        QStandardItem *itemDisk = new QStandardItem(strDiskPct.data());
        QStandardItem *itemNet = new QStandardItem(strNetwork.data());
        QStandardItem *onlineTime = new QStandardItem(strOnline);

        setTableItems(row, 0, QList<QStandardItem *>() << itemCheck << itemName << itemStatus << itemAppStatus << itemImage << itemNodeAddress << itemCpu << itemMem << itemDisk<<itemNet << onlineTime);
        // 由于itemChecked槽函数中要判断item的容器容器状态是否时运行，所以必须插入后再设置状态
        if (-1 != ids[nodeId].indexOf(containerID))
        {
            itemCheck->setCheckState(Qt::Checked);
        }

        row++;
    }

    // 在刷新之后，若搜索关键字不为空，则进行搜索
    if (!getSearchKey().isEmpty())
    {
        search();
    }
}

void ContainerListPage::getContainerStartResult(const QString objId, const QPair<grpc::Status, container::StartReply> &reply)
{
    if (m_objId != objId)
        return;

    setBusy(false);
    clearCheckState();
    if (reply.first.ok())
    {
        getContainerList();
    }
    else
    {
        MessageDialog::message(tr("Start Container"),
                               tr("Start container failed!"),
                               tr("Error: %1").arg(reply.first.error_message().data()),
                               ":/images/error.svg",
                               MessageDialog::StandardButton::Ok);
    }
}

void ContainerListPage::getContainerStopResult(const QString objId, const QPair<grpc::Status, container::StopReply> &reply)
{
    if (m_objId != objId)
        return;

    setBusy(false);
    clearCheckState();
    if (reply.first.ok())
    {
        getContainerList();
    }
    else
    {
        MessageDialog::message(tr("Stop Container"),
                               tr("Stop container failed!"),
                               tr("Error: %1").arg(reply.first.error_message().data()),
                               ":/images/error.svg",
                               MessageDialog::StandardButton::Ok);
    }
}

void ContainerListPage::getContainerRestartResult(const QString objId, const QPair<grpc::Status, container::RestartReply> &reply)
{
    if (m_objId != objId)
        return;

    setBusy(false);
    clearCheckState();
    if (reply.first.ok())
    {
        getContainerList();
    }
    else
    {
        MessageDialog::message(tr("Restart Container"),
                               tr("Restart container failed!"),
                               tr("Error: %1").arg(reply.first.error_message().data()),
                               ":/images/error.svg",
                               MessageDialog::StandardButton::Ok);
    }
}

void ContainerListPage::getContainerRemoveResult(const QString objId, const QPair<grpc::Status, container::RemoveReply> &reply)
{
    if (m_objId != objId)
        return;

    setBusy(false);
    if (reply.first.ok())
    {
        getContainerList();
    }
    else
    {
        MessageDialog::message(tr("Remove Container"),
                               tr("Remove container failed!"),
                               tr("Error: %1").arg(reply.first.error_message().data()),
                               ":/images/error.svg",
                               MessageDialog::StandardButton::Ok);
    }
}

void ContainerListPage::getListTemplateFinishResult(const QString objId, const QPair<grpc::Status, container::ListTemplateReply> &reply)
{
    if (m_objId != objId)
        return;

    if (reply.first.ok())
    {
        m_templateMap.clear();
        int size = reply.second.data_size();
        if (size <= 0)
        {
            m_createFromTemplateAct->setDisabled(true);
            return;
        }
        for (auto data : reply.second.data())
        {
            auto cfg = data.conf();
            int tempId = data.id();
            int nodeId = data.node_id();
            QString name = QString::fromStdString(cfg.name().data());
            m_templateMap.insert(tempId, QPair<int, QString>{nodeId, name});
        }
        m_createFromTemplateAct->setDisabled(false);
    }
    else
        m_createFromTemplateAct->setDisabled(true);
}

void ContainerListPage::updateContainerVersionFinished(const QString objId, const QPair<grpc::Status, container::UpdateContainerVersionReply> &reply)
{
    if (m_objId != objId)
        return;

    if (!reply.first.ok())
    {
        MessageDialog::message(tr("Update Container Version"),
                               tr("Update container version failed!"),
                               tr("Error: %1").arg(reply.first.error_message().data()),
                               ":/images/error.svg",
                               MessageDialog::StandardButton::Ok);
        KLOG_WARNING() << "Failed to update container version:" << reply.first.error_message().data();
        return;
    }

    getContainerList();
}

void ContainerListPage::getNetworkListResult(const QString objId, const QPair<grpc::Status, network::ListReply> &reply)
{
    if (m_objId != objId)
        return;

    if (reply.first.ok())
    {
        m_networksMap.clear();
        for (auto ifs : reply.second.virtual_ifs())
        {
            int nodeId = ifs.node_id();
            auto name = ifs.name();
            auto subnet = ifs.ip_address() + "/" + std::to_string(ifs.ip_mask_len());
            // 后面加空格，是为了防止在3.3-6Nari系统中下拉列表项显示不全
            // TODO:QListView item计算中文长度有误，后续完善
            QString str = QString("%1 (%2:%3)    ")
                              .arg(QString::fromStdString(name))
                              .arg(tr("Subnet"))
                              .arg(QString::fromStdString(subnet));
            KLOG_DEBUG() << "Get network info. "
                         << "node id:" << nodeId << "network info:" << str;
            m_networksMap.insert(nodeId, str);
        }
    }
    else
    {
        KLOG_WARNING() << "Get network list result failed: " << reply.first.error_message().data();
    }
}

void ContainerListPage::getNodeListResult(QString objId, const QPair<Status, node::ListReply> &reply)
{
    if (m_objId != objId)
        return;

    if (!reply.first.ok())
    {
        KLOG_WARNING() << "Get node list result failed:" << reply.first.error_message().data();
        return;
    }

    qDeleteAll(m_nodeInfoMap);
    m_nodeInfoMap.clear();

    for (auto n : reply.second.nodes())
    {
        auto nodeId = n.id();
        auto nodeInfo = new NodeInfo;
        nodeInfo->nodeID = nodeId;
        std::string address = n.address();
        if (!address.empty())
        {
            nodeInfo->nodeAddr = QString::fromStdString(address);
        }
        else
        {
            nodeInfo->nodeAddr = QString();
        }
        
        // 安全地获取节点状态信息
        if (n.has_status())
        {
            if (n.status().has_cpu_stat())
            {
                nodeInfo->totalCPU = n.status().cpu_stat().total();
            }
            if (n.status().has_mem_stat())
            {
                nodeInfo->totalMemory = n.status().mem_stat().total();
            }
        }

        KLOG_DEBUG() << "Get node info:"
                     << "id: " << nodeInfo->nodeID
                     << "address:" << nodeInfo->nodeAddr
                     << "tatol cpu:" << nodeInfo->totalCPU
                     << "tatol memory:" << nodeInfo->totalMemory;
        m_nodeInfoMap.insert(nodeId, nodeInfo);
    }
}

void ContainerListPage::getListImageFinishedResult(QString objId, const QPair<Status, image::ListReply> &reply)
{
    if (m_objId != objId)
        return;

    if (!reply.first.ok())
    {
        KLOG_WARNING() << "Get image list result failed:" << reply.first.error_message().data();
        return;
    }

    m_imageInfos.clear();
    for (auto info : reply.second.images())
    {
        auto image = QString::fromStdString(info.name());
        m_imageInfos.append(image);
    }
}

void ContainerListPage::getTemplateList()
{
    Container::getInstance().listTemplate(m_objId);
}

void ContainerListPage::getNetworkInfo(int64_t node_id)
{
    Network::getInstance().listNetwork(m_objId, node_id);
}

void ContainerListPage::getNodeInfo()
{
    Node::getInstance().listNode(m_objId);
}

void ContainerListPage::getImageInfo()
{
    Image::getInstance().listImage(m_objId);
}

void ContainerListPage::refresh(const QString keyword, bool clear)
{
    if (clear)
        clearCheckState();

    clearText();
    if (keyword.isEmpty())
    {
        // gRPC->拿数据->填充内容
        getContainerList();
        getTemplateList();
        getNetworkInfo(-1);  //-1返回所有节点的网卡信息
        getNodeInfo();
        getImageInfo();
    }
}

int ContainerListPage::popupAuthDialog()
{
    auto authDialog = new AuthorizationDialog(this);
    QString user;
    UserConfiguration::getInstance().readConfig(CONFIG_SETTING_TYPE_LOGIN, GROUP_CURRENT_USER, USERNAME, user);
    authDialog->setUserName(user);
    auto ret = authDialog->exec();

    return ret;
}

void ContainerListPage::getContainerList()
{
    std::vector<int64_t> vecNodeId;
    if (m_nodeId < 0)
    {
        Container::getInstance().listContainer(m_objId, vecNodeId, true);  // 获取所有容器
    }
    else
    {
        KLOG_DEBUG() << "Get container list of node " << m_nodeId;
        vecNodeId.push_back(m_nodeId);
        Container::getInstance().listContainer(m_objId, vecNodeId, true);  // 获取某节点下的容器
    }
}

void ContainerListPage::showEvent(QShowEvent *event)
{
    m_timer->start(TIMEOUT);
    TablePage::showEvent(event);
}

void ContainerListPage::hideEvent(QHideEvent *event)
{
    m_timer->stop();
    TablePage::hideEvent(event);
}

bool ContainerListPage::isContainerAppOnline(const QMap<QString, QVariant> &info)
{
    const qint64 nodeId = info.value(NODE_ID).toLongLong();
    const QString containerId = info.value(CONTAINER_ID).toString();
    return isListAppScriptGraphicRunning(nodeId, containerId);
}

bool ContainerListPage::findFirstAppOnlineContainer(const QList<QMap<QString, QVariant>> &rows, QString *nameOut)
{
    for (const auto &info : rows)
    {
        if (isContainerAppOnline(info))
        {
            if (nameOut)
                *nameOut = info.value(CONTAINER_NAME).toString();
            return true;
        }
    }
    return false;
}

bool ContainerListPage::findFirstAppOfflineContainer(const QList<QMap<QString, QVariant>> &rows, QString *nameOut)
{
    for (const auto &info : rows)
    {
        if (!isContainerAppOnline(info))
        {
            if (nameOut)
                *nameOut = info.value(CONTAINER_NAME).toString();
            return true;
        }
    }
    return false;
}

void ContainerListPage::updateBatchOpButtonsFromSelection(bool hasRunningCtn)
{
    if (QPushButton *delBtn = m_batchOpBtnMap.value(OPERATION_BUTTOM_CONTAINER_LIST_DELETE))
        delBtn->setDisabled(hasRunningCtn);

    const QList<QMap<QString, QVariant>> rows = getCheckedItemInfo(1);
    if (rows.isEmpty())
    {
        if (QPushButton *btn = m_batchOpBtnMap.value(OPERATION_BUTTOM_CONTAINER_LIST_APP_START_STOP))
            btn->setEnabled(true);
        if (m_actAppRun)
            m_actAppRun->setEnabled(true);
        if (m_actAppStop)
            m_actAppStop->setEnabled(true);
        if (m_actAppRestart)
            m_actAppRestart->setEnabled(true);
        return;
    }

    bool allRunning = true;
    bool allOffline = true;
    bool allAppOnline = true;
    bool allAppOffline = true;
    for (const auto &info : rows)
    {
        const bool isRunning = info.value(CONTAINER_STATUS).toString() == QLatin1String(CONTAINER_STATUS_RUNNING);
        const bool isAppOnline = isContainerAppOnline(info);
        if (!isRunning)
            allRunning = false;
        if (isRunning)
            allOffline = false;
        if (!isAppOnline)
            allAppOnline = false;
        if (isAppOnline)
            allAppOffline = false;
    }

    if (QPushButton *runBtn = m_batchOpBtnMap.value(OPERATION_BUTTOM_CONTAINER_LIST_RUN))
        runBtn->setEnabled(!allRunning);
    if (QPushButton *stopBtn = m_batchOpBtnMap.value(OPERATION_BUTTOM_CONTAINER_LIST_STOP))
        stopBtn->setEnabled(!allOffline);
    if (QPushButton *restartBtn = m_batchOpBtnMap.value(OPERATION_BUTTOM_CONTAINER_LIST_RESTART))
        restartBtn->setEnabled(!allOffline);

    if (QPushButton *btn = m_batchOpBtnMap.value(OPERATION_BUTTOM_CONTAINER_LIST_APP_START_STOP))
        btn->setEnabled(!allOffline);

    if (m_actAppRun)
        m_actAppRun->setEnabled(!allAppOnline);
    if (m_actAppStop)
        m_actAppStop->setEnabled(!allAppOffline);
    if (m_actAppRestart)
        m_actAppRestart->setEnabled(!allAppOffline);
}

void ContainerListPage::getCheckedItemsId(QMap<int64_t, QStringList> &ids)
{
    QList<QMap<QString, QVariant>> info = getCheckedItemInfo(1);

    foreach (auto idMap, info)
    {
        int64_t node_id = idMap.value(NODE_ID).toInt();
        ids[node_id].append(idMap.value(CONTAINER_ID).toString());
    }
}

void ContainerListPage::getItemId(int row, QMap<int64_t, QStringList> &ids)
{
    auto item = getItem(row, 1);
    QMap<QString, QVariant> idMap = item->data().value<QMap<QString, QVariant>>();

    auto nodeId = idMap.value(NODE_ID).toInt();
    ids[nodeId].append(idMap.value(CONTAINER_ID).toString());
}

void ContainerListPage::onItemClicked(const QModelIndex &index)
{
    if (index.column() != 1)
        return;

    auto item = getItem(index.row(), index.column());
    if (item)
    {
        auto infoMap = item->data().value<QMap<QString, QVariant>>();
        emit sigContainerNameClicked(infoMap);
    }
}

void ContainerListPage::onItemEntered(const QModelIndex &index)
{
    if (index.column() == 1)
    {
        this->setCursor(Qt::PointingHandCursor);
    }
    else if (this->cursor().shape() != Qt::ArrowCursor)
    {
        this->setCursor(Qt::ArrowCursor);
    }
}

void ContainerListPage::operateContainer(ContainerSettingType type, int row)
{
    if (!m_containerSetting)
    {
        m_containerSetting = new ContainerSetting(type);
        m_containerSetting->setNodeInfos(m_nodeInfoMap);
        m_containerSetting->setImageList(m_imageInfos);
        m_containerSetting->setNetworkInfos(m_networksMap);
        switch (type)
        {
        case CONTAINER_SETTING_TYPE_CONTAINER_EDIT:
        {
            auto item = getItem(row, 1);
            auto idMap = item->data().value<QMap<QString, QVariant>>();
            int nodeId = idMap.value(NODE_ID).toInt();
            QString containerId = idMap.value(CONTAINER_ID).toString();
            m_containerSetting->getContainerInspect(nodeId, containerId);
            break;
        }
        case CONTAINER_SETTING_TYPE_CONTAINER_CREATE_FROM_TEMPLATE:
        {
            if (!m_templateMap.isEmpty())
                m_containerSetting->setTemplateList(m_templateMap);
            m_containerSetting->getTemplateInspect();
            break;
        }
        case CONTAINER_SETTING_TYPE_CONTAINER_GENERATE_TEMPLATE:
        {
            auto item = getItem(row, 1);
            auto idMap = item->data().value<QMap<QString, QVariant>>();
            int nodeId = idMap.value(NODE_ID).toInt();
            QString containerId = idMap.value(CONTAINER_ID).toString();
            m_containerSetting->getContainerInspect(nodeId, containerId);
            break;
        }
        default:
            break;
        }

        int screenNum = QApplication::desktop()->screenNumber(QCursor::pos());
        QRect screenGeometry = QApplication::desktop()->screenGeometry(screenNum);
        m_containerSetting->move(screenGeometry.x() + (screenGeometry.width() - m_containerSetting->width()) / 2,
                                 screenGeometry.y() + (screenGeometry.height() - m_containerSetting->height()) / 2);

        m_containerSetting->show();
        connect(m_containerSetting, &ContainerSetting::destroyed,
                [=]
                {
                    m_containerSetting->deleteLater();
                    m_containerSetting = nullptr;
                });
        connect(m_containerSetting, &ContainerSetting::sigUpdateContainer,
                [=]
                {
                    getContainerList();
                });
    }
}

void ContainerListPage::initButtons()
{
    // 创建按钮及菜单
    QPushButton *btnCreate = new QPushButton(this);
    btnCreate->setText(tr("Create"));
    btnCreate->setObjectName("btnCreate");
    btnCreate->setFixedSize(QSize(78, 32));
    btnCreate->setStyleSheet("#btnCreate{background-color:#2EB3FF;"
                             "border:none;"
                             "border-radius: 4px;"
                             "font-size:12px;"
                             "color:#ffffff;}"
                             "#btnCreate:hover{background-color:#77ceff;}"
                             "#btnCreate:disabled{color:#919191;background:#393939;}"
                             "#btnCreate:focus{outline:none;}"
                             "#btnCreate::menu-indicator{image: url(:/images/down-arrow.svg);"
                             "subcontrol-position: right center;"
                             "subcontrol-origin: padding;"
                             " left: -5px;}");

    QMenu *btnCreateMenu = new QMenu(btnCreate);
    btnCreateMenu->setObjectName("btnCreateMenu");

    QFont font = btnCreateMenu->font();
    font.setPixelSize(12);
    btnCreateMenu->setFont(font);

    QAction *create = btnCreateMenu->addAction(tr("Create container"));
    m_createFromTemplateAct = btnCreateMenu->addAction(tr("Create container from template"));
    btnCreate->setMenu(btnCreateMenu);
    connect(create, &QAction::triggered, this, &ContainerListPage::onActCreate);
    connect(m_createFromTemplateAct, &QAction::triggered, this, &ContainerListPage::onActCopyConfig);

    // 其他按钮及菜单
    const QMap<int, QString> btnNameMap = {
        {OPERATION_BUTTOM_CONTAINER_LIST_RUN, tr("Run")},
        {OPERATION_BUTTOM_CONTAINER_LIST_STOP, tr("Stop")},
        {OPERATION_BUTTOM_CONTAINER_LIST_RESTART, tr("Restart")},
        {OPERATION_BUTTOM_CONTAINER_LIST_DELETE, tr("Delete")}};

    for (auto iter = btnNameMap.begin(); iter != btnNameMap.end(); iter++)
    {
        QString name = iter.value();
        QPushButton *btn = new QPushButton(this);
        if (name == tr("Delete"))
        {
            btn->setObjectName("btn");
            btn->setStyleSheet("#btn{background-color:#ff4b4b;"
                               "border:none;"
                               "border-radius: 4px;"
                               "color:#ffffff;"
                               "font-size:12px;}"
                               "#btn:hover{ background-color:#ff6c6c;}"
                               "#btn:focus{outline:none;}"
                               "#btn:disabled{color:#919191;background:#393939;}");
        }
        else
        {
            btn->setObjectName("btn");
            btn->setStyleSheet("#btn{background-color:#2eb3ff;"
                               "border:none;"
                               "border-radius: 4px;"
                               "color:#ffffff;"
                               "font-size:12px;}"
                               "#btn:hover{ background-color:#77ceff;}"
                               "#btn:focus{outline:none;}"
                               "#btn:disabled{color:#919191;background:#393939;}");
        }
        btn->setText(name);
        btn->setFixedSize(QSize(78, 32));
        m_batchOpBtnMap.insert(iter.key(), btn);
    }

    // 删除右侧：「应用」下拉，样式与「创建」一致，菜单为运行/停止/重启（与左侧批量按钮行为相同）
    QPushButton *btnAppBatch = new QPushButton(this);
    btnAppBatch->setText(tr("App Start Stop"));
    btnAppBatch->setObjectName("btnAppBatch");
    btnAppBatch->setFixedSize(QSize(78, 32));
    btnAppBatch->setStyleSheet("#btnAppBatch{background-color:#2EB3FF;"
                               "border:none;"
                               "border-radius: 4px;"
                               "font-size:12px;"
                               "color:#ffffff;}"
                               "#btnAppBatch:hover{background-color:#77ceff;}"
                               "#btnAppBatch:disabled{color:#919191;background:#393939;}"
                               "#btnAppBatch:focus{outline:none;}"
                               "#btnAppBatch::menu-indicator{image: url(:/images/down-arrow.svg);"
                               "subcontrol-position: right center;"
                               "subcontrol-origin: padding;"
                               " left: -5px;}");

    QMenu *appBatchMenu = new QMenu(btnAppBatch);
    appBatchMenu->setObjectName("btnCreateMenu");
    QFont appMenuFont = appBatchMenu->font();
    appMenuFont.setPixelSize(12);
    appBatchMenu->setFont(appMenuFont);
    QAction *actAppRun = appBatchMenu->addAction(tr("Run"));
    QAction *actAppStop = appBatchMenu->addAction(tr("Stop"));
    QAction *actAppRestart = appBatchMenu->addAction(tr("Restart"));
    btnAppBatch->setMenu(appBatchMenu);
    connect(actAppRun, &QAction::triggered, this, &ContainerListPage::onAppRun);
    connect(actAppStop, &QAction::triggered, this, &ContainerListPage::onAppStop);
    connect(actAppRestart, &QAction::triggered, this, &ContainerListPage::onAppRestart);
    m_batchOpBtnMap.insert(OPERATION_BUTTOM_CONTAINER_LIST_APP_START_STOP, btnAppBatch);

    connect(m_batchOpBtnMap[OPERATION_BUTTOM_CONTAINER_LIST_RUN], SIGNAL(clicked()), this, SLOT(onBtnRun()));
    connect(m_batchOpBtnMap[OPERATION_BUTTOM_CONTAINER_LIST_STOP], SIGNAL(clicked()), this, SLOT(onBtnStop()));
    connect(m_batchOpBtnMap[OPERATION_BUTTOM_CONTAINER_LIST_RESTART], SIGNAL(clicked()), this, SLOT(onBtnRestart()));
    connect(m_batchOpBtnMap[OPERATION_BUTTOM_CONTAINER_LIST_DELETE], &QPushButton::clicked, this, &ContainerListPage::onBtnDelete);

    connect(this, &ContainerListPage::sigDisableDelBtn,
            [this](bool hasRunningCtn)
            {
                m_batchOpBtnMap[OPERATION_BUTTOM_CONTAINER_LIST_DELETE]->setDisabled(hasRunningCtn);
                if (QPushButton *btn = m_batchOpBtnMap.value(OPERATION_BUTTOM_CONTAINER_LIST_APP_START_STOP))
                    btn->setEnabled(true);
            });

    addSingleOperationButton(btnCreate);
    QList<QPushButton *> batchBtns = m_batchOpBtnMap.values();
    batchBtns.removeAll(btnAppBatch);
    addBatchOperationButtons(batchBtns);
    addSingleOperationWidget(btnAppBatch);
    btnAppBatch->setEnabled(true);
    setOpBtnEnabled(OPERATOR_BUTTON_TYPE_SINGLE, false);
    setOpBtnEnabled(OPERATOR_BUTTON_TYPE_BATCH, false);
}

void ContainerListPage::initTable()
{
    QStringList tableHHeaderDate = {
        "",
        QString(tr("Container Name")),
        QString(tr("Status")),
        QString(tr("Application status")),
        QString(tr("Image")),
        QString(tr("Node")),
        "CPU",
        QString(tr("Memory")),
        QString(tr("Disk(MB)")),
        QString(tr("Network(MB/s)")),
        QString(tr("Online Time")),
        QString(tr("Quick Actions"))};
    // 缩小默认列宽；关闭横向滚动条并让列随视口压缩（避免 AdjustToContents + stretchLast 导致整表宽超出窗口）
    setHeaderSections(tableHHeaderDate, 64, 148, 16);
    setTableHorizontalFitViewportWidth(true);
    QList<int> sortablCol = {1};
    setSortableCols(sortablCol);
    setTableActions(tableHHeaderDate.size() - 1, QMap<ACTION_BUTTON_TYPE, QPair<QString, QString>>{{ACTION_BUTTON_TYPE_APP, QPair<QString, QString>{tr("App"), ":/images/container-manager.svg"}},
                                                                                                   {ACTION_BUTTON_TYPE_MONITOR, QPair<QString, QString>{tr("Monitor"), ":/images/monitor.svg"}},
                                                                                                   {ACTION_BUTTON_TYPE_EDIT, QPair<QString, QString>{tr("Edit"), ":/images/edit.svg"}},
                                                                                                   {ACTION_BUTTON_TYPE_TERINAL, QPair<QString, QString>{tr("Terminal"), ":/images/terminal.svg"}},
                                                                                                   {ACTION_BUTTON_TYPE_MENU, QPair<QString, QString>{tr("More"), ":/images/more.svg"}}});

    setTableDefaultContent("-");

    connect(this, &ContainerListPage::sigApp, this, &ContainerListPage::onApp);
    connect(this, &ContainerListPage::sigMonitor, this, &ContainerListPage::onMonitor);
    connect(this, &ContainerListPage::sigEdit, this, &ContainerListPage::onEdit);
    connect(this, SIGNAL(sigRun(QModelIndex)), this, SLOT(onBtnRun(QModelIndex)));
    connect(this, SIGNAL(sigStop(QModelIndex)), this, SLOT(onBtnStop(QModelIndex)));
    connect(this, SIGNAL(sigRestart(QModelIndex)), this, SLOT(onBtnRestart(QModelIndex)));
    connect(this, &ContainerListPage::sigGenerateTemp, this, &ContainerListPage::onActGenerateTemp);
    connect(this, &ContainerListPage::sigActUpdateImage, this, &ContainerListPage::onActUpdateImage);

    connect(this, &ContainerListPage::sigItemClicked, this, &ContainerListPage::onItemClicked);
    connect(this, &ContainerListPage::sigItemEntered, this, &ContainerListPage::onItemEntered);
}

void ContainerListPage::initConnect()
{
    connect(&Container::getInstance(), &Container::listTemplateFinished, this, &ContainerListPage::getListTemplateFinishResult);
    connect(&Network::getInstance(), &Network::listNetworkFinished, this, &ContainerListPage::getNetworkListResult);
    connect(&Node::getInstance(), &Node::listNodeFinished, this, &ContainerListPage::getNodeListResult);
    connect(&Image::getInstance(), &Image::listImageFinished, this, &ContainerListPage::getListImageFinishedResult);

    connect(&Container::getInstance(), &Container::listContainerFinished, this, &ContainerListPage::getContainerListResult, Qt::UniqueConnection);
    connect(&Container::getInstance(), &Container::startContainerFinished, this, &ContainerListPage::getContainerStartResult, Qt::UniqueConnection);
    connect(&Container::getInstance(), &Container::stopContainerFinished, this, &ContainerListPage::getContainerStopResult, Qt::UniqueConnection);
    connect(&Container::getInstance(), &Container::restartContainerFinished, this, &ContainerListPage::getContainerRestartResult, Qt::UniqueConnection);
    connect(&Container::getInstance(), &Container::removeContainerFinished, this, &ContainerListPage::getContainerRemoveResult, Qt::UniqueConnection);

    connect(&Container::getInstance(), &Container::updateContainerVersionFinished, this, &ContainerListPage::updateContainerVersionFinished, Qt::UniqueConnection);
}

void ContainerListPage::updateInfo(QString keyword)
{
    refresh(keyword, true);
}

void ContainerListPage::setNodeID(qint64 nodeID)
{
    m_nodeId = nodeID;
}
