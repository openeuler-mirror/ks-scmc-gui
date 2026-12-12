/**
 * @file          /ks-scmc-gui/src/common/monitor-dialog.cpp
 * @brief         
 * @author        yuanxing <yuanxing@kylinos.com>
 * @copyright (c) 2022 KylinSec. All rights reserved.
 */
#include "monitor-dialog.h"
#include <QVBoxLayout>
#include "monitor-content.h"
MonitorDialog::MonitorDialog(int nodeId, const std::string &containerId = "", QWidget *parent) : KiranTitlebarWindow(parent)
{
    setIcon(QIcon(":/images/logo.png"));
    setAttribute(Qt::WA_DeleteOnClose);
    setTitle(tr("Monitor"));
    //#132957 应用级模态会阻塞主窗口输入，按照需求改为非模态窗口
    setWindowModality(Qt::NonModal);
    refreshMonitor(nodeId, containerId);
}

QSize MonitorDialog::sizeHint() const
{
    return QSize(1630, 820);
}

void MonitorDialog::ensureMonitorContent()
{
    if (m_monitorContent)
    {
        return;
    }
    auto *mainVLayout = new QVBoxLayout(getWindowContentWidget());
    mainVLayout->setMargin(0);
    m_monitorContent = new MonitorContent(getWindowContentWidget());
    mainVLayout->addWidget(m_monitorContent);
}

void MonitorDialog::refreshMonitor(int nodeId, const std::string &containerId)
{
    ensureMonitorContent();
    m_monitorContent->updateMonitorInfo(nodeId, containerId);
}
