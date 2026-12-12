/**
 * @file          src/base/interface/common.cpp
 * @brief
 * @author        yuanxing <yuanxing@kylinsec.com>
 * @copyright (c) 2020 ~ 2025 KylinSec Co., Ltd.
 */

#include "common.h"

#include <QMutexLocker>

Common::Common(QObject *parent) : QObject(parent)
{
    QMutexLocker locker(&mutex);
    qRegisterMetaType<ImageTransmissionStatus>("ImageTransmissionStatus");
}

Common::~Common()
{
}

std::string Common::getAuthKey()
{
    return s_authKey;
}

void Common::setAuthKey(std::string str)
{
    s_authKey = str;
}

QString Common::transferKey(const QString &name, const QString &version, const QString &transferSessionId)
{
    if (!transferSessionId.isEmpty())
        return transferSessionId;
    return name + "-" + version;
}

void Common::stopTransfer(const QString &name, const QString &version, bool isStop, const QString &transferSessionId)
{
    QMutexLocker locker(&mutex);
    m_transferStatusMap.insert(transferKey(name, version, transferSessionId), isStop);
}

bool Common::isTransferStoped(const QString &name, const QString &version, const QString &transferSessionId)
{
    const QString key = transferKey(name, version, transferSessionId);
    if (m_transferStatusMap.contains(key))
        return m_transferStatusMap.value(key);
    return false;
}
