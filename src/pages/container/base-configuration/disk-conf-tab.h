/**
 * @file          src/pages/container/base-configuration/disk-conf-tab.h
 * @brief
 * @author        yuanxing <yuanxing@kylinsec.com>
 * @copyright (c) 2020 ~ 2025 KylinSec Co., Ltd.
 */

#ifndef DISKCONFTAB_H
#define DISKCONFTAB_H

#include <QWidget>
#include "proto/container.grpc.pb.h"

namespace Ui
{
class DiskConfTab;
}

class DiskConfTab : public QWidget
{
    Q_OBJECT

public:
    explicit DiskConfTab(QWidget* parent = nullptr, bool allowEditNameAndMountPoint = false);
    ~DiskConfTab();

    void setSpeed(container::ResourceLimit* cfg);
    void getSpeed(container::ResourceLimit* cfg);

    void setDiskLimit(container::ResourceLimit* cfg);
    bool getDiskLimit(container::ResourceLimit* cfg, QString& errMsg);
    void setDiskLimitEditable(bool editable);

    void setExtraDiskInfo(const container::ContainerDisk* disk);
    bool getExtraDiskInfo(container::ContainerDisk* disk, QString& errMsg) const;

    void setExtraDiskMode(bool enable);
    void setExtraDiskEditable(bool editable);
    void setExtraDiskDefaults(const QString &diskName, const QString &mountPoint, double sizeGB = 5.0);
private:
    Ui::DiskConfTab* ui;
    bool m_extraDiskMode;
};

#endif  // DISKCONFTAB_H
