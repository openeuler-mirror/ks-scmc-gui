/**
 * @file          /ks-scmc-gui/src/pages/image/transmission-item.cpp
 * @brief         
 * @author        yuanxing <yuanxing@kylinos.com>
 * @copyright (c) 2022 KylinSec. All rights reserved.
 */
#include "transmission-item.h"
#include <QPainter>
#include <QStyleOption>
#include "common/message-dialog.h"
#include "ui_transmission-item.h"
TransmissionItem::TransmissionItem(QWidget *parent) : QWidget(parent),
                                                      ui(new Ui::TransmissionItem)
{
    ui->setupUi(this);
    ui->btn_close->setIcon(QIcon(":/images/btn_close_n.svg"));
    ui->progressBar->setRange(0, 100);
    ui->progressBar->setTextVisible(false);

    //由于传输没有暂停状态，因此，点击关闭后直接移除传输item，停止传输
    connect(ui->btn_close, &QPushButton::clicked, this, &TransmissionItem::sigClose);
}

TransmissionItem::~TransmissionItem()
{
    delete ui;
}

void TransmissionItem::setName(QString name)
{
    QString newStr = name;
    QFontMetrics fontWidth(ui->lab_name->font());
    QString elideNote = fontWidth.elidedText(newStr, Qt::ElideRight, ui->lab_name->width());
    ui->lab_name->setText(elideNote);
    ui->lab_name->setToolTip(name);
}

void TransmissionItem::setVersion(QString version)
{
    QString newStr = version;
    QFontMetrics fontWidth(ui->lab_version->font());
    QString elideNote = fontWidth.elidedText(newStr, Qt::ElideRight, ui->lab_version->width());
    ui->lab_version->setText(elideNote);
    ui->lab_version->setToolTip(version);
}

void TransmissionItem::setStatus(ImageTransmissionStatus status, const QString &detail)
{
    m_status = status;
    QString strStatus;
    bool allowClose = true;
    switch (status)
    {
    case IMAGE_TRANSMISSION_STATUS_CALCULATING:
        strStatus = detail.isEmpty() ? tr("Calculating checksum") : detail;
        ui->progressBar->setStyleSheet("#progressBar::chunk{background-color: #00921b;}");
        break;
    case IMAGE_TRANSMISSION_STATUS_UPLOADING:
        strStatus = detail.isEmpty() ? tr("Uploading") : detail;
        ui->progressBar->setStyleSheet("#progressBar::chunk{background-color: #00921b;}");
        break;
    case IMAGE_TRANSMISSION_STATUS_UPLOADING_AWAIT_SERVER:
        strStatus = detail.isEmpty() ? tr("Awaiting server confirmation") : detail;
        ui->progressBar->setStyleSheet("#progressBar::chunk{background-color: #00921b;}");
        allowClose = false;
        break;
    case IMAGE_TRANSMISSION_STATUS_UPLOADING_FAILED:
        strStatus = detail.isEmpty() ? tr("Uploading failed") : detail;
        ui->progressBar->setStyleSheet("#progressBar::chunk{background-color: #e53935;}");
        break;
    case IMAGE_TRANSMISSION_STATUS_UPLOADING_SUCCESSFUL:
        strStatus = detail.isEmpty() ? tr("Uploading successful") : detail;
        ui->progressBar->setStyleSheet("#progressBar::chunk{background-color: #00921b;}");
        break;
    case IMAGE_TRANSMISSION_STATUS_DOWNLOADING:
        strStatus = detail.isEmpty() ? tr("Downloading") : detail;
        ui->progressBar->setStyleSheet("#progressBar::chunk{background-color: #2eb3ff;}");
        break;
    case IMAGE_TRANSMISSION_STATUS_DOWNLOADING_FAILED:
        strStatus = detail.isEmpty() ? tr("Downloading failed") : detail;
        ui->progressBar->setStyleSheet("#progressBar::chunk{background-color: #2eb3ff;}");
        break;
    case IMAGE_TRANSMISSION_STATUS_DOWNLOADING_SUCCESSFUL:
        strStatus = detail.isEmpty() ? tr("Downloading successful") : detail;
        ui->progressBar->setStyleSheet("#progressBar::chunk{background-color: #2eb3ff;}");
        break;
    default:
        break;
    }
    ui->lab_status->setText(strStatus);
    ui->btn_close->setVisible(allowClose);
    ui->btn_close->setEnabled(allowClose);
}

void TransmissionItem::setRate(int rate)
{
    ui->lab_rate->setText(QString("%1%").arg(rate));
    ui->progressBar->setValue(rate);
}

void TransmissionItem::setTransferSessionId(const QString &sessionId)
{
    m_transferSessionId = sessionId;
}

QString TransmissionItem::name()
{
    return ui->lab_name->toolTip();
}

QString TransmissionItem::version()
{
    return ui->lab_version->toolTip();
}

QString TransmissionItem::transferSessionId() const
{
    return m_transferSessionId;
}

ImageTransmissionStatus TransmissionItem::status()
{
    return m_status;
}

void TransmissionItem::paintEvent(QPaintEvent *event)
{
    QStyleOption opt;
    opt.init(this);
    QPainter p(this);
    style()->drawPrimitive(QStyle::PE_Widget, &opt, &p, this);
    QWidget::paintEvent(event);
}
