/**
 * @file          /ks-scmc-gui/src/pages/image/transmission-item.h
 * @brief         
 * @author        yuanxing <yuanxing@kylinos.com>
 * @copyright (c) 2022 KylinSec. All rights reserved.
 */
#ifndef TRANSMISSIONITEM_H
#define TRANSMISSIONITEM_H

#include <QWidget>
#include "def.h"
namespace Ui
{
class TransmissionItem;
}

class TransmissionItem : public QWidget
{
    Q_OBJECT

public:
    explicit TransmissionItem(QWidget *parent = nullptr);
    ~TransmissionItem();
    void setName(QString name);
    void setVersion(QString version);
    void setStatus(ImageTransmissionStatus status, const QString &detail = QString());
    void setRate(int rate);
    void setTransferSessionId(const QString &sessionId);
    QString name();
    QString version();
    QString transferSessionId() const;
    ImageTransmissionStatus status();

protected:
    void paintEvent(QPaintEvent *event) override;

signals:
    void sigClose();

private:
    Ui::TransmissionItem *ui;
    ImageTransmissionStatus m_status;
    QString m_transferSessionId;
};

#endif  // TRANSMISSIONITEM_H
