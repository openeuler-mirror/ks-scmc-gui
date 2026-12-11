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
    
    // 默认：根分区（沿用现有行为，避免影响既有功能）
    ui->lineEdit_disk_name->setText(tr("Root Disk"));
    ui->lineEdit_mount_point->setText("/");
    setExtraDiskMode(allowEditNameAndMountPoint);

    ui->lineEdit_read_speed->setValidator(new QIntValidator(0, 4096));
    ui->lineEdit_write_speed->setValidator(new QIntValidator(0, 4096));
    // lineEdit_disk_size 的 QDoubleValidator 在 setExtraDiskMode 中按根盘/额外盘切换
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

void DiskConfTab::setDiskLimitEditable(bool editable)
{
    // 根磁盘的容量输入框可控（容器在线时不可调整）
    ui->lineEdit_disk_size->setReadOnly(!editable);
    const QString style = editable ? QString("") : QString("QLineEdit{background-color:#e8e8e8;color:#606060;}");
    ui->lineEdit_disk_size->setStyleSheet(style);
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
