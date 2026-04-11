/**
 * @file          src/pages/container/base-configuration/disk-conf-tab.cpp
 * @brief
 * @author        yuanxing <yuanxing@kylinsec.com>
 * @copyright (c) 2020 ~ 2025 KylinSec Co., Ltd.
 */

#include "disk-conf-tab.h"
#include <kiran-log/qt5-log-i.h>
#include <QChar>
#include <QIntValidator>
#include <QDoubleValidator>
#include "ui_disk-conf-tab.h"

namespace
{
bool isAllowedExtraDiskNameCodepoint(uint ucs4)
{
    if (ucs4 >= static_cast<uint>('0') && ucs4 <= static_cast<uint>('9'))
        return true;
    if (ucs4 >= static_cast<uint>('a') && ucs4 <= static_cast<uint>('z'))
        return true;
    if (ucs4 >= static_cast<uint>('A') && ucs4 <= static_cast<uint>('Z'))
        return true;
    return QChar::script(ucs4) == QChar::Script_Han;
}

bool isValidExtraDiskNameString(const QString &name)
{
    int i = 0;
    const int n = name.size();
    while (i < n)
    {
        const QChar hi = name.at(i);
        uint ucs4 = 0;
        if (hi.isHighSurrogate())
        {
            if (i + 1 >= n || !name.at(i + 1).isLowSurrogate())
                return false;
            ucs4 = QChar::surrogateToUcs4(hi, name.at(i + 1));
            i += 2;
        }
        else if (hi.isLowSurrogate())
        {
            return false;
        }
        else
        {
            ucs4 = hi.unicode();
            ++i;
        }
        if (!isAllowedExtraDiskNameCodepoint(ucs4))
            return false;
    }
    return true;
}
}  // namespace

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

void DiskConfTab::setExtraDiskMode(bool enable)
{
    m_extraDiskMode = enable;
    if (m_extraDiskMode)
    {
        ui->lineEdit_disk_name->setReadOnly(false);
        ui->lineEdit_mount_point->setReadOnly(false);
        ui->lineEdit_disk_name->setStyleSheet("");
        ui->lineEdit_mount_point->setStyleSheet("");
        ui->lineEdit_disk_name->setPlaceholderText(tr("Disk name, e.g. disk1"));
        ui->lineEdit_mount_point->setPlaceholderText(tr("Mount point, e.g. /data"));
        ui->lineEdit_disk_name->setMaxLength(20);
        ui->lineEdit_disk_size->setValidator(new QDoubleValidator(0.01, 500.0, 2, ui->lineEdit_disk_size));
        ui->lineEdit_disk_size->setPlaceholderText(tr("Extra disk size in GB, 0.01 to 500"));
    }
    else
    {
        ui->lineEdit_disk_name->setReadOnly(true);
        ui->lineEdit_mount_point->setReadOnly(true);
        ui->lineEdit_disk_name->setStyleSheet("QLineEdit{background-color:#e8e8e8;color:#606060;}");
        ui->lineEdit_mount_point->setStyleSheet("QLineEdit{background-color:#e8e8e8;color:#606060;}");
        ui->lineEdit_disk_name->setMaxLength(32767);
        ui->lineEdit_disk_size->setValidator(new QDoubleValidator(0.1, 1000.0, 2, ui->lineEdit_disk_size));
        ui->lineEdit_disk_size->setPlaceholderText(tr("Disk size limit in GB, default 5"));
    }
}

void DiskConfTab::setExtraDiskEditable(bool editable)
{
    if (!m_extraDiskMode)
        return;

    // 名称/挂载点/容量：与后端一致，仅离线可改
    ui->lineEdit_disk_name->setReadOnly(!editable);
    ui->lineEdit_mount_point->setReadOnly(!editable);
    ui->lineEdit_disk_size->setReadOnly(!editable);

    const QString greyStyle = QString("QLineEdit{background-color:#e8e8e8;color:#606060;}");
    ui->lineEdit_disk_name->setStyleSheet(editable ? QString("") : greyStyle);
    ui->lineEdit_mount_point->setStyleSheet(editable ? QString("") : greyStyle);
    ui->lineEdit_disk_size->setStyleSheet(editable ? QString("") : greyStyle);

    // 读写限速：与根分区一致，运行中可修改（由 Agent Update + blkio 合并生效）
    ui->lineEdit_read_speed->setReadOnly(false);
    ui->lineEdit_write_speed->setReadOnly(false);
    ui->lineEdit_read_speed->setStyleSheet(QString(""));
    ui->lineEdit_write_speed->setStyleSheet(QString(""));
}

void DiskConfTab::setExtraDiskInfo(const container::ContainerDisk* disk)
{
    if (!disk)
        return;
    setExtraDiskMode(true);
    QString name = QString::fromStdString(disk->name());
    // 名称超过 20 字时仍完整展示（旧数据），保存时 getExtraDiskInfo 会校验
    ui->lineEdit_disk_name->setMaxLength(name.length() > 20 ? 32767 : 20);
    ui->lineEdit_disk_name->setText(name);
    ui->lineEdit_mount_point->setText(QString::fromStdString(disk->mount_point()));
    // size_mb -> GB
    if (disk->size_mb() > 0)
    {
        double gb = disk->size_mb() / 1024.0;
        ui->lineEdit_disk_size->setText(QString::number(gb, 'f', 2));
    }
    ui->lineEdit_read_speed->setText(QString::number(disk->disk_rbw()));
    ui->lineEdit_write_speed->setText(QString::number(disk->disk_wbw()));
}

void DiskConfTab::setExtraDiskDefaults(const QString &diskName, const QString &mountPoint, double sizeGB)
{
    setExtraDiskMode(true);
    ui->lineEdit_disk_name->setText(diskName);
    ui->lineEdit_mount_point->setText(mountPoint);
    if (sizeGB <= 0)
        sizeGB = 5.0;
    ui->lineEdit_disk_size->setText(QString::number(sizeGB, 'f', 2));
    ui->lineEdit_read_speed->setText(QStringLiteral("0"));
    ui->lineEdit_write_speed->setText(QStringLiteral("0"));
}

bool DiskConfTab::getExtraDiskInfo(container::ContainerDisk* disk, QString& errMsg) const
{
    if (!disk)
        return false;
    QString name = ui->lineEdit_disk_name->text().trimmed();
    QString mp = ui->lineEdit_mount_point->text().trimmed();
    if (name.isEmpty())
    {
        errMsg = tr("Disk name is required");
        return false;
    }
    if (!isValidExtraDiskNameString(name))
    {
        errMsg = tr("Invalid disk name: only digits, letters and Chinese characters are allowed; special characters are not allowed.");
        return false;
    }
    if (name.length() > 20)
    {
        errMsg = tr("Disk name must be at most 20 characters");
        return false;
    }
    if (mp.isEmpty() || !mp.startsWith("/"))
    {
        errMsg = tr("Mount point must be an absolute path");
        return false;
    }

    // size: reuse existing input field (GB) and convert to MB
    QString diskSizeText = ui->lineEdit_disk_size->text().trimmed();
    if (diskSizeText.isEmpty())
        diskSizeText = "5";
    bool ok = false;
    double diskSizeGB = diskSizeText.toDouble(&ok);
    if (!ok)
    {
        errMsg = tr("Extra disk size must be a number");
        return false;
    }
    if (diskSizeGB < 0.01)
    {
        errMsg = tr("Extra disk size cannot be less than 0.01 GB");
        return false;
    }
    if (diskSizeGB > 500.0)
    {
        errMsg = tr("Extra disk size cannot exceed 500 GB");
        return false;
    }

    QString rsText = ui->lineEdit_read_speed->text().trimmed();
    QString wsText = ui->lineEdit_write_speed->text().trimmed();
    int readSpeed = 0;
    int writeSpeed = 0;
    if (!rsText.isEmpty())
    {
        bool okR = false;
        readSpeed = rsText.toInt(&okR);
        if (!okR || readSpeed < 0 || readSpeed > 4096)
        {
            errMsg = tr("Extra disk read speed must be an integer from 0 to 4096 (MB/s)");
            return false;
        }
    }
    if (!wsText.isEmpty())
    {
        bool okW = false;
        writeSpeed = wsText.toInt(&okW);
        if (!okW || writeSpeed < 0 || writeSpeed > 4096)
        {
            errMsg = tr("Extra disk write speed must be an integer from 0 to 4096 (MB/s)");
            return false;
        }
    }

    disk->set_name(name.toStdString());
    disk->set_mount_point(mp.toStdString());
    disk->set_size_mb(diskSizeGB * 1024.0);
    disk->set_disk_rbw(readSpeed);
    disk->set_disk_wbw(writeSpeed);
    return true;
}
