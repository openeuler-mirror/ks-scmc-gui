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
    QString getTerminalConfig(QString nodeAddr, QString containerName, QString appexec = "", int nodeSshPort = 0);
    void getSslConfig(bool &enable, QString &ca, QString &cert, QString &key);
    bool getTimeoutLogoutDisable();

     // 保存和加载 detached GUI 应用的 PID
    void saveDetachedPid(int64_t nodeId, const std::string &containerId, qint64 appID, qint64 pid);
    void removeDetachedPid(int64_t nodeId, const std::string &containerId, qint64 appID);
    qint64 loadDetachedPid(int64_t nodeId, const std::string &containerId, qint64 appID);
    QMap<qint64, qint64> loadAllDetachedPids(int64_t nodeId, const std::string &containerId);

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
