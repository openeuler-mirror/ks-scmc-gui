/**
 * @file          /ks-scmc-gui/src/base/load-configuration.h
 * @brief
 * @author        yuanxing <yuanxing@kylinos.com>
 * @copyright (c) 2022 KylinSec. All rights reserved.
 */
#ifndef LOADCONFIGURATION_H
#define LOADCONFIGURATION_H

#include <QMap>
#include <QSettings>
#include <QString>
#include <string>

/** 列表页等共用的 detached PID 进程内缓存键：nodeId|containerId */
inline QString detachedPidMemoryCacheKey(qint64 nodeId, const QString &containerId)
{
    return QString::number(nodeId) + QLatin1Char('|') + containerId;
}

class LoadConfiguration : public QObject
{
    Q_OBJECT
public:
    static LoadConfiguration &Instance();
    LoadConfiguration(QObject *parent = nullptr);
    ~LoadConfiguration();
    // 日志用：将 sshpass -p 后的口令替换为占位符，避免泄露 
    static QString redactSshpassInCmdForLog(const QString &cmd);
    /** 与容器应用页一致：本机起终端 + SSH，在容器内图形环境执行 appexec（如 /app.sh）；nodeSshPort 非 0 时经 injectSshPort 注入 ssh -p */
    bool startDetachedGraphicApp(const QString &nodeAddr, const QString &containerName, const QString &appexec, qint64 *pidOut = nullptr, int nodeSshPort = 0);
    QString getTerminalConfig(QString nodeAddr, QString containerName, QString appexec = "", int nodeSshPort = 0);
    /** 节点 SSH 端口解析：读缓存、TCP 可达性校验，不足则从服务端拉取并写回缓存 */
    enum NodeSshPortResolveResult {
        NodeSshPortResolveOk = 0,
        NodeSshPortResolveFetchFailed,
        NodeSshPortResolveUnreachable
    };
    /** 成功时 *portOut 为可用端口（含 0 表示使用 ssh 默认）；正端口均已通过 TCP 探测 */
    static NodeSshPortResolveResult loadCachedNodeSshPort(qint64 nodeId, const QString &nodeAddr, int *portOut);
    static void saveCachedNodeSshPort(qint64 nodeId, int port);
    void getSslConfig(bool &enable, QString &ca, QString &cert, QString &key);
    bool getTimeoutLogoutDisable();

     // 保存和加载 detached GUI 应用的 PID
    void saveDetachedPid(int64_t nodeId, const std::string &containerId, qint64 appID, qint64 pid);
    void removeDetachedPid(int64_t nodeId, const std::string &containerId, qint64 appID);
    qint64 loadDetachedPid(int64_t nodeId, const std::string &containerId, qint64 appID);
    QMap<qint64, qint64> loadAllDetachedPids(int64_t nodeId, const std::string &containerId);
    /** 读取单条 detached PID（含 pid==0），不存在则返回 false */
    bool tryGetDetachedPid(int64_t nodeId, const std::string &containerId, qint64 appID, qint64 *pidOut);
    /** 加载并校验：pid>0 时 kill -0，失效项会从配置中删除 */
    QMap<qint64, qint64> loadValidatedDetachedPids(int64_t nodeId, const std::string &containerId);

private:
    void initConfig();
    void setValue();
    void getTerminalCmd();
    QString _getTerminalConfig();
    void _getSslConfig();
    void injectSshPort(QString &cmd, int nodeSshPort) const;

private:
    QSettings *m_settings;
    bool m_enable;
    QString m_ca;
    QString m_cert;
    QString m_key;
    QString m_cmd;
    QString m_totalCmd;
};

#endif  // LOADCONFIGURATION_H
