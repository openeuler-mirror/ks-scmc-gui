/**
 * @file          src/pages/container/base-configuration/disk-conf-tab.cpp
 * @brief
 * @author        yuanxing <yuanxing@kylinsec.com>
 * @copyright (c) 2020 ~ 2025 KylinSec Co., Ltd.
 */

#include "disk-conf-tab.h"
#include <kiran-log/qt5-log-i.h>
#include <QIntValidator>
#include <QDoubleValidator>
#include "ui_disk-conf-tab.h"

DiskConfTab::DiskConfTab(QWidget* parent, bool allowEditNameAndMountPoint) : QWidget(parent),
                                            ui(new Ui::DiskConfTab),
                                            m_extraDiskMode(false)
{
    ui->setupUi(this);

    ui->lineEdit_read_speed->setTextMargins(10, 0, 0, 0);
    ui->lineEdit_write_speed->setTextMargins(10, 0, 0, 0);
    ui->lineEdit_disk_size->setTextMargins(10, 0, 0, 0);
    ui->lineEdit_disk_name->setTextMargins(10, 0, 0, 0);
    ui->lineEdit_mount_point->setTextMargins(10, 0, 0, 0);

    ui->lineEdit_read_speed->setPlaceholderText(tr("0-4096, default 0"));
    ui->lineEdit_write_speed->setPlaceholderText(tr("0-4096, default 0"));
    ui->lineEdit_disk_size->setPlaceholderText(tr("Disk size limit in GB, default 5"));

    ui->lineEdit_read_speed->setText("0");
    ui->lineEdit_write_speed->setText("0");
    ui->lineEdit_disk_size->setText("5");  // 默认 5GB
    
    // 磁盘名和挂载点固定为根分区的值，设置为只读
    // 目前只支持根分区的限制和修改，后续会考虑支持其他分区
    ui->lineEdit_disk_name->setText(tr("Root Disk"));  // 固定值：根磁盘
    ui->lineEdit_mount_point->setText("/");  // 固定值：根目录挂载点
    ui->lineEdit_disk_name->setReadOnly(true);
    ui->lineEdit_mount_point->setReadOnly(true);
    ui->lineEdit_disk_name->setStyleSheet("QLineEdit{background-color:#e8e8e8;color:#606060;}");
    ui->lineEdit_mount_point->setStyleSheet("QLineEdit{background-color:#e8e8e8;color:#606060;}");

    ui->lineEdit_read_speed->setValidator(new QIntValidator(0, 4096));
    ui->lineEdit_write_speed->setValidator(new QIntValidator(0, 4096));
    ui->lineEdit_disk_size->setValidator(new QDoubleValidator(0.1, 1000.0, 2));
}

DiskConfTab::~DiskConfTab()
{
    delete ui;
}

void DiskConfTab::setSpeed(container::ResourceLimit* cfg)
{
    if (!cfg)
        return;

    auto readSpeed = cfg->disk_rbw();
    auto writeSpeed = cfg->disk_wbw();
    KLOG_INFO() << "Get disk speed from backed:"
                << "read speed:" << readSpeed
                << "write speed:" << writeSpeed;

    ui->lineEdit_read_speed->setText(QString::number(readSpeed));
    ui->lineEdit_write_speed->setText(QString::number(writeSpeed));
}

void DiskConfTab::getSpeed(container::ResourceLimit* cfg)
{
    if (!cfg)
        return;

    auto readSpeed = ui->lineEdit_read_speed->text().toInt();
    auto writeSpeed = ui->lineEdit_write_speed->text().toInt();

    KLOG_INFO() << "Set disk speed to backed:"
                << "read speed:" << readSpeed
                << "write speed:" << writeSpeed;

    cfg->set_disk_rbw(readSpeed);
    cfg->set_disk_wbw(writeSpeed);
}

void DiskConfTab::setDiskLimit(container::ResourceLimit* cfg)
{
    if (!cfg)
        return;

    double diskLimitMB = cfg->disk_limit();
    if (diskLimitMB > 0.0)
    {
        // 转换为 GB 显示
        double diskLimitGB = diskLimitMB / 1024.0;
        ui->lineEdit_disk_size->setText(QString::number(diskLimitGB, 'f', 2));
    }
    else
    {
        // 如果没有设置限制，默认显示 5GB
        ui->lineEdit_disk_size->setText("5");
    }
    
    KLOG_INFO() << "Get disk limit from backend:"
                << "disk limit:" << diskLimitMB << "MB";
}

bool DiskConfTab::getDiskLimit(container::ResourceLimit* cfg, QString& errMsg)
{
    if (!cfg)
        return false;

    QString diskSizeText = ui->lineEdit_disk_size->text().trimmed();
    if (diskSizeText.isEmpty())
    {
        // 如果为空，设置为默认值 5GB
        diskSizeText = "5";
        ui->lineEdit_disk_size->setText(diskSizeText);
    }

    bool ok = false;
    double diskSizeGB = diskSizeText.toDouble(&ok);
    if (!ok || diskSizeGB <= 0)
    {
        errMsg = tr("Disk size limit must be a positive number");
        return false;
    }

    // 检查最大值：1000GB
    if (diskSizeGB > 1000.0)
    {
        errMsg = tr("Disk size limit cannot exceed 1000 GB");
        return false;
    }

    // 转换为 MB
    double diskSizeMB = diskSizeGB * 1024.0;

    cfg->set_disk_limit(diskSizeMB);
    
    KLOG_INFO() << "Set disk limit to backend:"
                << "disk limit:" << diskSizeMB << "MB";

    return true;
}
