/**
 * @file          /ks-scmc-gui/src/base/load-configuration.cpp
 * @brief
 * @author        yuanxing <yuanxing@kylinos.com>
 * @copyright (c) 2022 KylinSec. All rights reserved.
 */
#include "load-configuration.h"
#include "base/interface/node.h"
#include <kiran-log/qt5-log-i.h>
#include <QByteArray>
#include <QFileInfo>
#include <QProcess>
#include <QSettings>
#include <QString>
#include <QMap>
#include <QRegExp>
#include <QRegularExpression>
#include <QTcpSocket>

#define VERSION_NAME "version"
#define VERSION_NUMBER "1.1.2"
#define SSL_GROUP_NAME "ssl"
#define SSL_ENABLE "enable"
#define SSL_CA "ca"
#define SSL_CERT "cert"
#define SSL_KEY "key"
#define TERMINAL_GROUP_NAME "terminal"
#define TERMINAL_CMD "cmd"
#define TERMINAL_RCFILE "rcfile"
#define TERMINAL_TOTAL_CMD "total_cmd"
#define TIMEOUT_LOGOUT_DISABLE "timeout_logout_disable"
#define DETACHED_PIDS_GROUP_NAME "detached_pids"

namespace
{
/** 与节点 ks-scmc 账号配套的免交互密码（由 sshpass 传给 ssh） */
QString nodeSshPassword()
{
    static const unsigned char kEnc[] = {0x20, 0x2a, 0x2f, 0x24, 0x2d, 0x65, 0x61, 0x73, 0x7f, 0x70};
    static const char kKey[] = "KSCMC";
    constexpr int n = int(sizeof(kEnc));
    constexpr int keyLen = int(sizeof(kKey) - 1);
    QByteArray out(n, Qt::Uninitialized);
    for (int i = 0; i < n; ++i)
        out[i] = static_cast<char>(kEnc[i] ^ static_cast<unsigned char>(kKey[i % keyLen]));
    return QString::fromLatin1(out);
}

QString sshpassPrefix()
{
    return QStringLiteral("sshpass -p ") + nodeSshPassword() + QLatin1Char(' ');
}

/**
 * ssh 命令前注入sshpass,实现免交互登录
 */
QString ensureSshpassInTerminalCmd(QString cmd)
{
    if (cmd.contains(QLatin1String("sshpass")))
        return cmd;
    const QString p = sshpassPrefix();
    if (cmd.contains(QLatin1String("-e \"ssh ")))
        return cmd.replace(QLatin1String("-e \"ssh "), QStringLiteral("-e \"") + p + QLatin1String("ssh "));
    if (cmd.contains(QLatin1String("-e 'ssh ")))
        return cmd.replace(QLatin1String("-e 'ssh "), QStringLiteral("-e '") + p + QLatin1String("ssh "));
    if (cmd.contains(QLatin1String("-e ssh ")))
        return cmd.replace(QLatin1String("-e ssh "), QStringLiteral("-e ") + p + QLatin1String("ssh "));
    return cmd;
}

constexpr int kSshProbeTimeoutMs = 1000;

int readStoredNodeSshPort(qint64 nodeId)
{
    if (nodeId <= 0)
    {
        return 0;
    }
    QSettings cache(QSettings::IniFormat, QSettings::UserScope, "kylinsec", "ks-scmc-config");
    const int port = cache.value(QStringLiteral("ssh_port_cache/%1").arg(nodeId), 0).toInt();
    if (port <= 0 || port > 65535)
    {
        return 0;
    }
    return port;
}

bool isNodeSshPortTcpReachable(const QString &host, int port)
{
    if (host.isEmpty() || port <= 0 || port > 65535)
    {
        return false;
    }
    QTcpSocket socket;
    socket.connectToHost(host, static_cast<quint16>(port));
    const bool connected = socket.waitForConnected(kSshProbeTimeoutMs);
    socket.abort();
    return connected;
}

/**
 * 读缓存端口并做 TCP 探测；不可达或缺失时向服务端拉取，正端口再次探测通过后写回缓存。
 * 返回 Ok 时：*portOut 为 0（走 ssh 默认）或已探测可达的正端口。
 */
LoadConfiguration::NodeSshPortResolveResult resolveNodeSshPortWithProbe(qint64 nodeId, const QString &nodeAddr, int *portOut)
{
    if (!portOut)
    {
        return LoadConfiguration::NodeSshPortResolveFetchFailed;
    }
    if (nodeId <= 0 || nodeAddr.trimmed().isEmpty())
    {
        *portOut = 0;
        return LoadConfiguration::NodeSshPortResolveFetchFailed;
    }

    int sshPort = readStoredNodeSshPort(nodeId);
    if (sshPort > 0 && !isNodeSshPortTcpReachable(nodeAddr, sshPort))
    {
        KLOG_INFO() << "Cached SSH port is unreachable, fallback to server query";
        sshPort = 0;
    }
    if (sshPort <= 0)
    {
        const auto reply = Node::getInstance().getNodeDefaultPort(nodeId);
        if (!reply.first.ok())
        {
            KLOG_WARNING() << "Fetch SSH port from server failed:" << QString::fromStdString(reply.first.error_message());
            *portOut = 0;
            return LoadConfiguration::NodeSshPortResolveFetchFailed;
        }

        sshPort = reply.second.sshd_port();
        if (sshPort > 0)
        {
            if (!isNodeSshPortTcpReachable(nodeAddr, sshPort))
            {
                KLOG_WARNING() << "Fetched SSH port is unreachable:" << sshPort;
                *portOut = 0;
                return LoadConfiguration::NodeSshPortResolveUnreachable;
            }
            LoadConfiguration::saveCachedNodeSshPort(nodeId, sshPort);
            KLOG_INFO() << "Updated cached SSH port:" << sshPort;
        }
    }

    *portOut = sshPort;
    return LoadConfiguration::NodeSshPortResolveOk;
}
} // namespace

LoadConfiguration::LoadConfiguration(QObject *parent) : m_settings(nullptr)
{
    m_settings = new QSettings(QSettings::IniFormat, QSettings::UserScope, "kylinsec", "ks-scmc-config");
    initConfig();
    _getSslConfig();
}

LoadConfiguration::~LoadConfiguration()
{
    if (m_settings)
    {
        delete m_settings;
        m_settings = nullptr;
    }
}

QString LoadConfiguration::redactSshpassInCmdForLog(const QString &cmd)
{
    QString logCmd = cmd;
    logCmd.replace(QRegExp(QStringLiteral("sshpass -p \\S+")), QStringLiteral("sshpass -p ******"));
    return logCmd;
}

void LoadConfiguration::saveCachedNodeSshPort(qint64 nodeId, int port)
{
    if (nodeId <= 0 || port <= 0 || port > 65535)
    {
        return;
    }
    QSettings cache(QSettings::IniFormat, QSettings::UserScope, "kylinsec", "ks-scmc-config");
    cache.setValue(QStringLiteral("ssh_port_cache/%1").arg(nodeId), port);
}

LoadConfiguration::NodeSshPortResolveResult LoadConfiguration::loadCachedNodeSshPort(qint64 nodeId, const QString &nodeAddr, int *portOut)
{
    return resolveNodeSshPortWithProbe(nodeId, nodeAddr, portOut);
}

QString LoadConfiguration::getTerminalConfig(QString nodeAddr, QString containerName, QString appexec, int nodeSshPort)
{
    QString cmd = _getTerminalConfig();
    QString result;
    if (appexec.isEmpty())
    {
        result = cmd.replace("${nodeAddr}", nodeAddr).replace("${containerName}", containerName).replace("${appexec}", "");
    }
    else
    {
        result = cmd.replace("${nodeAddr}", nodeAddr).replace("${containerName}", containerName).replace("${appexec}", appexec);
    }

    injectSshPort(result, nodeSshPort);

    return ensureSshpassInTerminalCmd(result);
}

bool LoadConfiguration::startDetachedGraphicApp(const QString &nodeAddr, const QString &containerName, const QString &appexec, qint64 *pidOut, int nodeSshPort)
{
    QString cmd = getTerminalConfig(nodeAddr, containerName, appexec, nodeSshPort);
    
    KLOG_DEBUG() << "Detached graphic container command:" << redactSshpassInCmdForLog(cmd);
    qint64 pid = 0;
    bool ok = QProcess::startDetached(QStringLiteral("/bin/sh"), QStringList() << QStringLiteral("-c") << cmd, QString(), &pid);
    if (pidOut)
        *pidOut = pid;
    return ok;
}

void LoadConfiguration::injectSshPort(QString &cmd, int nodeSshPort) const
{
    if (cmd.isEmpty() || nodeSshPort <= 0 || nodeSshPort > 65535 || nodeSshPort == 22)
    {
        return;
    }
    if (cmd.contains(QRegularExpression(QStringLiteral(R"(ssh\s+-Xt\s+-p\s+\d+)"))) ||
        cmd.contains(QRegularExpression(QStringLiteral(R"(ssh\s+-X\s+-p\s+\d+)"))))
    {
        return;
    }

    QString needle = QStringLiteral("ssh -Xt ");
    int idx = cmd.indexOf(needle);
    if (idx < 0)
    {
        needle = QStringLiteral("ssh -X ");
        idx = cmd.indexOf(needle);
    }
    if (idx < 0)
    {
        return;
    }
    cmd.insert(idx + needle.size(), QStringLiteral("-p %1 ").arg(nodeSshPort));
}

void LoadConfiguration::getSslConfig(bool &enable, QString &ca, QString &cert, QString &key)
{
    enable = m_enable;
    ca = m_ca;
    cert = m_cert;
    key = m_key;
}

LoadConfiguration &LoadConfiguration::Instance()
{
    static LoadConfiguration loadCfg;
    return loadCfg;
}

void LoadConfiguration::initConfig()
{
    getTerminalCmd();
    QFileInfo fileinfo(m_settings->fileName());
    if (!fileinfo.isFile())
    {
        KLOG_DEBUG() << "Create config file";
        setValue();
    }
    else
    {
        KLOG_DEBUG() << "Config version:" << QString(m_settings->value(VERSION_NAME).toString()) << VERSION_NUMBER;
        if (QString(m_settings->value(VERSION_NAME).toString()) != VERSION_NUMBER)
        {
            KLOG_DEBUG() << "Update config file";
            m_settings->clear();
            setValue();
        }
    }
}

void LoadConfiguration::setValue()
{
    m_settings->setValue(VERSION_NAME, VERSION_NUMBER);
    m_settings->beginGroup(TERMINAL_GROUP_NAME);
    m_settings->setValue(TERMINAL_CMD, m_cmd);
    m_settings->setValue(TERMINAL_RCFILE, "/etc/ks-scmc/graphic_rc");
    m_settings->setValue(TERMINAL_TOTAL_CMD, m_totalCmd);
    m_settings->setValue(TIMEOUT_LOGOUT_DISABLE, "false");
    m_settings->endGroup();
    m_settings->beginGroup(SSL_GROUP_NAME);
    m_settings->setValue(SSL_ENABLE, "false");
    m_settings->setValue(SSL_CA, "/etc/ks-scmc/x509/ca.pem");
    m_settings->setValue(SSL_CERT, "/etc/ks-scmc/x509/client-cert.pem");
    m_settings->setValue(SSL_KEY, "/etc/ks-scmc/x509/client-key.pem");
    m_settings->endGroup();
    m_settings->sync();
}

void LoadConfiguration::getTerminalCmd()
{
    const QString sshCmd = sshpassPrefix()
                           + QStringLiteral("ssh -Xt -o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null "
                                            "ks-scmc@${nodeAddr} sudo /etc/ks-scmc/access-container-gui ${containerName} ${appexec}");
    if (0 == QProcess::execute("which mate-terminal"))
    {
        m_cmd = "mate-terminal --disable-factory -e";
        m_totalCmd = m_cmd + " \"" + sshCmd + "\"";
    }
    else
    {
        if (0 == QProcess::execute("which konsole"))
        {
            m_cmd = "konsole --hide-tabbar --nofork -e";
            m_totalCmd = m_cmd + " " + sshCmd;
        }
    }    

    // 日志打印去掉密码信息
    KLOG_INFO() << "Terminal command constructed:" << redactSshpassInCmdForLog(m_totalCmd);
}

QString LoadConfiguration::_getTerminalConfig()
{
    QString cmd = m_settings->value(QString(TERMINAL_GROUP_NAME) + "/" + QString(TERMINAL_TOTAL_CMD)).toString();
    if (cmd.isEmpty())
    {
        cmd = m_totalCmd;
    }

    return cmd;
}

void LoadConfiguration::_getSslConfig()
{
    m_settings->beginGroup(SSL_GROUP_NAME);
    QString enableVal = m_settings->value(SSL_ENABLE).toString();
    QString caVal = m_settings->value(SSL_CA).toString();
    QString certVal = m_settings->value(SSL_CERT).toString();
    QString keyVal = m_settings->value(SSL_KEY).toString();
    m_settings->endGroup();

    m_enable = enableVal == "true" ? true : false;
    if (!m_enable)
    {
        return;
    }

    if (!caVal.isEmpty())
    {
        QFile file(caVal);
        if (file.open(QIODevice::ReadOnly))
        {
            KLOG_DEBUG() << "ca file size:" << file.size();
            m_ca = file.readAll();
            file.close();
        }
        else
        {
            KLOG_WARNING() << "ca:" << caVal << file.errorString();
        }
    }

    if (!certVal.isEmpty())
    {
        m_cert = "error";
        QFile file(certVal);
        if (file.open(QIODevice::ReadOnly))
        {
            KLOG_DEBUG() << "cert file size:" << file.size();
            if (0 != file.size())
            {
                m_cert = file.readAll();
            }
            file.close();
        }
        else
        {
            KLOG_WARNING() << "cert:" << certVal << file.errorString();
        }
    }

    if (!keyVal.isEmpty())
    {
        m_key = "error";
        QFile file(keyVal);
        if (file.open(QIODevice::ReadOnly))
        {
            KLOG_DEBUG() << "key file size:" << file.size();
            if (0 != file.size())
            {
                m_key = file.readAll();
            }
            file.close();
        }
        else
        {
            KLOG_WARNING() << "key:" << keyVal << file.errorString();
        }
    }
}

bool LoadConfiguration::getTimeoutLogoutDisable()
{
    m_settings->beginGroup(TERMINAL_GROUP_NAME);
    QString value = m_settings->value(TIMEOUT_LOGOUT_DISABLE).toString();
    m_settings->endGroup();
    
    // 如果配置不存在或为空，返回 false
    if (value.isEmpty())
    {
        return false;
    }
    
    return value == "true";
}

void LoadConfiguration::saveDetachedPid(int64_t nodeId, const std::string &containerId, qint64 appID, qint64 pid)
{
    // 使用 nodeId_containerId_appID 作为唯一标识
    QString key = QString("node_%1_container_%2_app_%3")
                      .arg(nodeId)
                      .arg(QString::fromStdString(containerId))
                      .arg(appID);
    
    m_settings->beginGroup(DETACHED_PIDS_GROUP_NAME);
    m_settings->setValue(key, pid);
    m_settings->endGroup();
    m_settings->sync();
    
    KLOG_DEBUG() << "Saved detached PID:" << key << "=" << pid;
}

void LoadConfiguration::removeDetachedPid(int64_t nodeId, const std::string &containerId, qint64 appID)
{
    QString key = QString("node_%1_container_%2_app_%3")
                      .arg(nodeId)
                      .arg(QString::fromStdString(containerId))
                      .arg(appID);
    
    m_settings->beginGroup(DETACHED_PIDS_GROUP_NAME);
    m_settings->remove(key);
    m_settings->endGroup();
    m_settings->sync();
    
    KLOG_DEBUG() << "Removed detached PID:" << key;
}

qint64 LoadConfiguration::loadDetachedPid(int64_t nodeId, const std::string &containerId, qint64 appID)
{
    QString key = QString("node_%1_container_%2_app_%3")
                      .arg(nodeId)
                      .arg(QString::fromStdString(containerId))
                      .arg(appID);
    
    m_settings->beginGroup(DETACHED_PIDS_GROUP_NAME);
    bool ok;
    qint64 pid = m_settings->value(key, -1).toLongLong(&ok);
    m_settings->endGroup();
    
    if (ok && pid > 0)
    {
        KLOG_DEBUG() << "Loaded detached PID:" << key << "=" << pid;
        return pid;
    }
    
    return -1;  // 返回 -1 表示未找到或无效
}

QMap<qint64, qint64> LoadConfiguration::loadAllDetachedPids(int64_t nodeId, const std::string &containerId)
{
    QMap<qint64, qint64> result;
    
    QString prefix = QString("node_%1_container_%2_app_").arg(nodeId).arg(QString::fromStdString(containerId));
    
    m_settings->beginGroup(DETACHED_PIDS_GROUP_NAME);
    QStringList keys = m_settings->allKeys();
    
    for (const QString &key : keys)
    {
        if (key.startsWith(prefix))
        {
            // 提取 appID: "node_X_container_Y_app_Z" -> Z
            QString appIdStr = key.mid(prefix.length());
            bool ok;
            qint64 appID = appIdStr.toLongLong(&ok);
            
            if (ok)
            {
                // 直接从配置读取 PID（包括 0）
                bool pidOk;
                qint64 pid = m_settings->value(key, -1).toLongLong(&pidOk);
                if (pidOk && pid >= 0)  // 包括 pid == 0 的情况
                {
                    result[appID] = pid;
                }
            }
        }
    }
    m_settings->endGroup();
    
    KLOG_DEBUG() << "Loaded" << result.size() << "detached PIDs for node" << nodeId << "container" << QString::fromStdString(containerId);
    return result;
}

bool LoadConfiguration::tryGetDetachedPid(int64_t nodeId, const std::string &containerId, qint64 appID, qint64 *pidOut)
{
    QString key = QString("node_%1_container_%2_app_%3")
                      .arg(nodeId)
                      .arg(QString::fromStdString(containerId))
                      .arg(appID);

    m_settings->beginGroup(DETACHED_PIDS_GROUP_NAME);
    if (!m_settings->contains(key))
    {
        m_settings->endGroup();
        return false;
    }
    bool pidOk = false;
    qint64 pid = m_settings->value(key).toLongLong(&pidOk);
    m_settings->endGroup();

    if (!pidOk || pid < 0)
        return false;
    if (pidOut)
        *pidOut = pid;
    return true;
}

QMap<qint64, qint64> LoadConfiguration::loadValidatedDetachedPids(int64_t nodeId, const std::string &containerId)
{
    QMap<qint64, qint64> loadedPids = loadAllDetachedPids(nodeId, containerId);
    QMap<qint64, qint64> result;

    for (auto it = loadedPids.begin(); it != loadedPids.end(); ++it)
    {
        qint64 appID = it.key();
        qint64 pid = it.value();

        if (pid > 0)
        {
            QProcess checkProcess;
            checkProcess.start(QStringLiteral("kill"), QStringList() << QStringLiteral("-0") << QString::number(pid));
            checkProcess.waitForFinished();

            if (checkProcess.exitCode() == 0)
            {
                result[appID] = pid;
                KLOG_DEBUG() << "Restored detached PID from config: appID=" << appID << ", PID=" << pid;
            }
            else
            {
                removeDetachedPid(nodeId, containerId, appID);
                KLOG_DEBUG() << "Removed invalid detached PID from config: appID=" << appID << ", PID=" << pid;
            }
        }
        else if (pid == 0)
        {
            result[appID] = 0;
            KLOG_DEBUG() << "Restored detached PID (unknown) from config: appID=" << appID;
        }
    }

    return result;
}