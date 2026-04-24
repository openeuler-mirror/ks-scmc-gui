/**
 * @file          src/pages/audit/log-setting/log-setting-view.cpp
 * @brief
 * @author        yuanxing <yuanxing@kylinsec.com>
 * @copyright (c) 2020 ~ 2025 KylinSec Co., Ltd.
 */

#include "log-setting-view.h"
#include <kiran-log/qt5-log-i.h>
#include <QIntValidator>
#include <QLabel>
#include <QVBoxLayout>
#include "common/message-dialog.h"
#include "notification-manager.h"
LogSettingView::LogSettingView(QWidget *parent) : Page(parent),
                                                  m_edit(nullptr),
                                                  m_btn_cancel(nullptr),
                                                  m_btn_confirm(nullptr)
{
    m_ObjId = Logging::generateId(this);
    initUI();
    initConnect();
}

LogSettingView::~LogSettingView()
{
}

void LogSettingView::updateInfo(QString keyword)
{
    Logging::getInstance().getLog(m_ObjId);
}

void LogSettingView::setPeriod(int days)
{
    m_edit->setText(QString::number(days));
}

int LogSettingView::getPeriod()
{
    return m_edit->text().toInt();
}

void LogSettingView::initConnect()
{
    connect(&Logging::getInstance(), &Logging::loggingGetLogFinished, this, &LogSettingView::getLogFinishedResult);
    connect(&Logging::getInstance(), &Logging::loggingSetLogFinished, this, &LogSettingView::setLogFinishedResult);
}

void LogSettingView::updateUI()
{
    updateInfo();
}

void LogSettingView::setLogFinishedResult(const QString objId, const QPair<grpc::Status, logging::SetLogReply> &reply)
{
    if (m_ObjId != objId)
        return;

    if (!reply.first.ok())
    {
        KLOG_WARNING() << "set log setting result failed: " << reply.first.error_message().data();
        MessageDialog::showInformation(tr("Failed to set log save days!"),
                                       QString(),
                                       QStringLiteral(":/images/error.svg"));
        return;
    }

    NotificationManager::sendNotify(tr("Set log save days successfully!"), "");
}
void LogSettingView::getLogFinishedResult(const QString objId, const QPair<grpc::Status, logging::GetLogReply> &reply)
{
    if (m_ObjId != objId)
        return;

    if (!reply.first.ok())
    {
        KLOG_WARNING() << "Get log setting result failed: " << reply.first.error_message().data();
        MessageDialog::showInformation(tr("Failed to set log save days!"),
                                       QString::fromStdString(reply.first.error_message()),
                                       QStringLiteral(":/images/error.svg"));
        return;
    }

    setPeriod(reply.second.save_log_days());
}

void LogSettingView::initUI()
{
    auto mainLayout = new QVBoxLayout(this);
    mainLayout->setMargin(0);
    mainLayout->setContentsMargins(24, 16, 0, 24);
    mainLayout->setSpacing(16);

    // 添加日期设置输入框
    auto layout = new QVBoxLayout();
    layout->setMargin(0);
    layout->setSpacing(10);
    auto label = new QLabel(this);
    label->setText(tr("Log Retention Period (Day)"));

    m_edit = new QLineEdit(this);
    m_edit->setPlaceholderText(tr("Please enter a number greater than or equal to 180 days"));
    m_edit->setMaxLength(3);
    m_edit->setValidator(new QIntValidator(1, 999, this));
    m_edit->setFixedSize(598, 40);

    layout->addWidget(label);
    layout->addWidget(m_edit);

    // 添加按钮
    auto buttonLayout = new QHBoxLayout();
    buttonLayout->setSpacing(24);
    m_btn_confirm = new QPushButton(this);
    m_btn_confirm->setObjectName("btn_confirm");
    m_btn_confirm->setText(tr("Confirm"));
    m_btn_confirm->setFixedSize(78, 32);

    m_btn_cancel = new QPushButton(this);
    m_btn_cancel->setText(tr("Cancel"));
    m_btn_cancel->setObjectName("btn_cancel");
    m_btn_cancel->setFixedSize(78, 32);

    m_btn_confirm->setStyleSheet("#btn_confirm{background-color:#2eb3ff;"
                                 "border:none;"
                                 "border-radius: 4px;"
                                 "color:#ffffff;}"
                                 "#btn_confirm:hover{ background-color:#77ceff;}"
                                 "#btn_confirm:focus{outline:none;}");
    m_btn_cancel->setStyleSheet("#btn_cancel{background-color:#393939;"
                                "border:none;"
                                "border-radius: 4px;"
                                "color:#ffffff;}"
                                "#btn_cancel:hover{ background-color:#454545;}"
                                "#btn_cancel:focus{outline:none;}");

    buttonLayout->addStretch();
    buttonLayout->addWidget(m_btn_confirm);
    buttonLayout->addWidget(m_btn_cancel);
    buttonLayout->addStretch();

    mainLayout->addLayout(layout);
    mainLayout->addStretch();
    mainLayout->addLayout(buttonLayout);

    connect(m_btn_cancel, &QPushButton::clicked, this, &LogSettingView::updateUI);
    connect(m_btn_confirm, &QPushButton::clicked, [this]()
            { 
                auto days = m_edit->text().toInt();
                if (days < 180)
                {
                    m_edit->clear();
                }
                else
                {
                    Logging::getInstance().setLog(m_ObjId, days);
                } });
}