/**
 * @file          /ks-scmc-gui/src/common/monitor-dialog.h
 * @brief         
 * @author        yuanxing <yuanxing@kylinos.com>
 * @copyright (c) 2022 KylinSec. All rights reserved.
 */
#ifndef MONITORDIALOG_H
#define MONITORDIALOG_H

#include <kiran-titlebar-window.h>
#include <QWidget>
class MonitorContent;

class MonitorDialog : public KiranTitlebarWindow
{
    Q_OBJECT
public:
    explicit MonitorDialog(int nodeId, const std::string &containerId, QWidget *parent = nullptr);
    virtual QSize sizeHint() const override;
    // 复用监控窗口时刷新节点/容器并重新拉取历史（含最新 memory_limit）
    void refreshMonitor(int nodeId, const std::string &containerId);

private:
    void ensureMonitorContent();
    MonitorContent *m_monitorContent = nullptr;
};

#endif  // MONITORDIALOG_H
