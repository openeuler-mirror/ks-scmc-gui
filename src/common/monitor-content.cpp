/**
 * @file          /ks-scmc-gui/src/common/monitor-content.cpp
 * @brief
 * @author        yuanxing <yuanxing@kylinos.com>
 * @copyright (c) 2022 KylinSec. All rights reserved.
 */
#include "monitor-content.h"
#include <kiran-log/qt5-log-i.h>
#include <widget-property-helper.h>
#include <QResizeEvent>
#include <QTime>
#include <cmath>
#include "date-picker/date-picker.h"
#include "flowlayout.h"
#include "ui_monitor-content.h"

#define CHART_SERIES_NAME_CPU QObject::tr("CPU Usage")
#define CHART_SERIES_NAME_MEMORY QObject::tr("Memory Usage")
#define CHART_SERIES_NAME_DISK QObject::tr("Disk Usage")
#define CHART_SERIES_NAME_NETWORK_RX QObject::tr("Network Receiving Speed")
#define CHART_SERIES_NAME_NETWORK_TX QObject::tr("Network Transmission Speed")

constexpr double K_BITE = 1024.0;

MonitorContent::MonitorContent(QWidget *parent) : QWidget(parent),
                                                  ui(new Ui::MonitorContent),
                                                  m_flowLayout(nullptr),
                                                  m_cpuChartForm(nullptr),
                                                  m_memoryChartForm(nullptr),
                                                  m_diskChartForm(nullptr),
                                                  m_netChartForm(nullptr),
                                                  m_xInterval(1),
                                                  m_datePicker(nullptr)
{
    ui->setupUi(this);
    m_objId = Container::getInstance().generateId(this);
    initUI();
    initChart();
    connect(ui->btn_refresh, &RefreshButton::clicked, this, &MonitorContent::updateCharts);
    connect(&Container::getInstance(), &Container::monitorHistoryFinished, this, &MonitorContent::getMonitorHistoryResult, Qt::UniqueConnection);
}

MonitorContent::~MonitorContent()
{
    delete ui;
    if (m_datePicker)
    {
        delete m_datePicker;
        m_datePicker = nullptr;
    }
}

void MonitorContent::updateMonitorInfo(qint64 nodeId, const std::string &containerId)
{
    clearChartPoint();
    if (nodeId >= 0)
    {
        m_nodeId = nodeId;
        m_containerId = containerId;
        ui->cb_select_cycle->setCurrentIndex(0);
        onCycleChanged(0);
    }
}

void MonitorContent::updateCharts()
{
    auto index = ui->cb_select_cycle->currentIndex();
    if (index >= 0 && index < CHART_CYCLE_CUSTOM)
    {
        onCycleChanged(index);
    }
    else
    {
        applyDatePicker();
    }
}

QSize MonitorContent::sizeHint() const
{
    return QSize(1630, 820);
}

void MonitorContent::initUI()
{
    setWindowModality(Qt::WindowModal);
    Kiran::WidgetPropertyHelper::setButtonType(ui->btn_apply, Kiran::BUTTON_Default);
    ui->widget_forms->installEventFilter(this);
    ui->widget_date_selete->hide();
    ui->btn_apply->hide();
    ui->widget_forms->resize(QSize(1634, 832));
    QDate currDate = QDate::currentDate();
    ui->btn_end->setText(currDate.toString("yy-MM-dd"));
    ui->btn_start->setText(currDate.addDays(-7).toString("yy-MM-dd"));

    m_datePicker = new DatePicker;
    connect(m_datePicker, &DatePicker::sigStartdateChange,
            [this](QString date)
            {
                ui->btn_start->setText(date);
            });
    connect(m_datePicker, &DatePicker::sigEndDateChange,
            [this](QString date)
            {
                ui->btn_end->setText(date);
            });

    m_flowLayout = new FlowLayout(0, 10, 10);
    ui->widget_forms->setLayout(m_flowLayout);

    m_cpuChartForm = new TrendChartForm(this);
    m_flowLayout->addWidget(m_cpuChartForm);

    m_memoryChartForm = new TrendChartForm(this);
    m_flowLayout->addWidget(m_memoryChartForm);

    m_diskChartForm = new TrendChartForm(this);
    m_flowLayout->addWidget(m_diskChartForm);

    m_netChartForm = new TrendChartForm(this);
    m_flowLayout->addWidget(m_netChartForm);

    ui->cb_select_cycle->addItem(tr("10 minutes"), CHART_CYCLE_TEN_MINUTE);
    ui->cb_select_cycle->addItem(tr("1 hour"), CHART_CYCLE_ONE_HOUR);
    ui->cb_select_cycle->addItem(tr("1 day"), CHART_CYCLE_ONE_DAY);
    ui->cb_select_cycle->addItem(tr("1 week"), CHART_CYCLE_ONE_WEEK);
    ui->cb_select_cycle->addItem(tr("Custom"), CHART_CYCLE_CUSTOM);
    ui->cb_select_cycle->setItemDelegate(new QStyledItemDelegate(this));
    connect(ui->cb_select_cycle, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &MonitorContent::onCycleChanged);

    connect(ui->btn_start, &DatePickButton::clicked, this, &MonitorContent::popupStartDatePicker);
    connect(ui->btn_end, &DatePickButton::clicked, this, &MonitorContent::popupEndDatePicker);
    connect(ui->btn_apply, &QPushButton::clicked, this, &MonitorContent::applyDatePicker);
}

void MonitorContent::initChart()
{
    QMap<QString, QString> cpuSeriesInfo = {{CHART_SERIES_NAME_CPU, "#2eb3ff"}};
    BuildCharts(m_cpuChartForm, cpuSeriesInfo, tr("CPU usage (%)"), "%d%%");

    QMap<QString, QString> memorySeriesInfo = {{CHART_SERIES_NAME_MEMORY, "#2eb3ff"}};
    BuildCharts(m_memoryChartForm, memorySeriesInfo, tr("Memory usage (%)"), "%d%%");

    QMap<QString, QString> diskSeriesInfo = {{CHART_SERIES_NAME_DISK, "#2eb3ff"}};
    BuildCharts(m_diskChartForm, diskSeriesInfo, tr("Disk usage (unit M)"), "%d");

    QMap<QString, QString> netSeriesInfo = {{CHART_SERIES_NAME_NETWORK_RX, "#2eb3ff"}, {CHART_SERIES_NAME_NETWORK_TX, "#F57900"}};
    BuildCharts(m_netChartForm, netSeriesInfo, tr("Network throughput (unit M)"), "%0.2f");
    m_netChartForm->setLegendVisible(true);
}

void MonitorContent::clearChartPoint()
{
    m_cpuChartForm->clearChart();
    m_memoryChartForm->clearChart();
    m_diskChartForm->clearChart();
    m_netChartForm->clearChart();
}

void MonitorContent::BuildCharts(TrendChartForm *chartForm, QMap<QString, QString> seriesinfo, QString yTitle, QString yformate)
{
    ChartInfo chartInfo;
    chartInfo.seriesInfo = seriesinfo;

    // 初始化记录前10分钟数据，1分钟间隔
    QDateTime currTime = QDateTime::currentDateTime();  // 获取当前时间
    QDateTime startDate = currTime.addSecs(-(60 * 10));
    m_xEnd = currTime;
    m_xStart = startDate;
    m_xTitle = tr("Time particle density(1 minute)");
    m_xFormat = "dd hh:mm";
    chartInfo.xStart = startDate;
    chartInfo.xEnd = currTime;
    chartInfo.xTitle = m_xTitle;
    chartInfo.xFormat = m_xFormat;
    chartInfo.yStart = 0;
    chartInfo.yEnd = 100;
    chartInfo.yTitle = yTitle;
    chartInfo.yFormat = yformate;
    chartForm->initChart(chartInfo);
}

int MonitorContent::getbit(double num)
{
    if (num < 1)
        return 0;
    return 1 + getbit(num / 10);
}

void MonitorContent::handleYValue(double &start, double &end, QString &unit)
{
    if (end <= 0)
        unit = "KB";
    else if (end <= 1)  //<1M
    {
        end = end * K_BITE;
        unit = "KB";
    }
    else if (end <= 1024)  //<1G
        unit = "MB";
    else if (end < 1024 * 1024)  // <1t
    {
        end = end / K_BITE;
        unit = "GB";
    }
    else
        unit = "GB";

    if (end > 0)
    {
        int bit = getbit(end);
        end = pow(10, bit);  // 10 bit
        start = 0;
    }
    else
    {
        auto positiveStart = fabs(start);
        int startBit = getbit(positiveStart);
        positiveStart = pow(10, startBit);
        start = -1 * positiveStart;
        end = 0;
    }
}

void MonitorContent::processCPUUsage(const container::MonitorHistoryReply &reply, const ChartInfo &baseInfo, double cpuLimit)
{
    if (reply.cpu_usage_size() <= 0)
    {
        m_cpuChartForm->clearChart(CHART_SERIES_NAME_CPU);
        return;
    }

    ChartInfo chart = baseInfo;
    QList<QPointF> pointList;

    double maxVal = 0.0;
    for (auto i : reply.cpu_usage())
    {
        double value = i.value() * 100;  // 转换为百分比
        QPointF point(QDateTime::fromTime_t(i.timestamp()).toMSecsSinceEpoch(), value);
        pointList.append(point);
        maxVal = qMax(maxVal, value);
    }

    chart.yStart = 0;
    if (m_containerId.empty())
    {
        // 主机 cadvisor cpu_usage_total：纵轴上限为整机核数 × 100%（可多核满载）
        chart.yEnd = qMax(maxVal, 100 * cpuLimit);
    }
    else
    {
        // 容器 cpu_usage_scmc：值为相对 CPU 配额比例 0～1，与内存图一致固定 0～100%
        chart.yEnd = 100;
    }
    chart.yFormat = "%d%%";
    chart.yTitle = tr("CPU usage (%)");

    m_cpuChartForm->updateChart(chart, pointList, CHART_SERIES_NAME_CPU);
}

void MonitorContent::processMemoryUsage(const container::MonitorHistoryReply &reply, const ChartInfo &baseInfo, double memoryLimit)
{
    if (reply.memory_usage_size() <= 0 || memoryLimit == 0)
    {
        m_memoryChartForm->clearChart(CHART_SERIES_NAME_MEMORY);
        return;
    }

    ChartInfo chart = baseInfo;
    QList<QPointF> pointList;

    for (auto i : reply.memory_usage())
    {
        double value = i.value() / memoryLimit * 100;  // 百分比
        QPointF point(QDateTime::fromTime_t(i.timestamp()).toMSecsSinceEpoch(), value);
        pointList.append(point);
    }

    chart.yStart = 0;
    chart.yEnd = 100;
    chart.yFormat = "%d%%";
    chart.yTitle = tr("Memory usage (%)");

    m_memoryChartForm->updateChart(chart, pointList, CHART_SERIES_NAME_MEMORY);
}

void MonitorContent::processDiskUsage(const container::MonitorHistoryReply &reply, const ChartInfo &baseInfo)
{
    if (reply.disk_usage_size() <= 0)
    {
        m_diskChartForm->clearChart(CHART_SERIES_NAME_DISK);
        return;
    }

    ChartInfo chart = baseInfo;
    QList<QPointF> pointList;
    QString unit;

    double maxVal = 0.0;
    double minVal = 0.0;

    // 先遍历一次获取最大值、最小值
    // 默认disk_usage()单位为MB
    for (auto i : reply.disk_usage())
    {
        double value = i.value();
        maxVal = qMax(maxVal, value);
        minVal = qMin(minVal, value);
    }

    // 根据最大值、最小值统一确定单位
    handleYValue(minVal, maxVal, unit);

    for (auto i : reply.disk_usage())
    {
        double value = i.value();
        if (unit == "KB")
            value = value * K_BITE;
        else if (unit == "GB")
            value = value / K_BITE;
        QPointF point(QDateTime::fromTime_t(i.timestamp()).toMSecsSinceEpoch(), value);
        pointList.append(point);
    }

    chart.yStart = minVal;
    chart.yEnd = maxVal;
    chart.yFormat = "%d";
    chart.yTitle = tr("Disk usage(unit %1)").arg(unit);

    m_diskChartForm->updateChart(chart, pointList, CHART_SERIES_NAME_DISK);
}

void MonitorContent::processNetworkUsage(const container::MonitorHistoryReply &reply, const ChartInfo &baseInfo, const QString &unit, const QString &title)
{
    if (!title.compare(CHART_SERIES_NAME_NETWORK_RX))  // RX 图表
    {
        QList<QPointF> rxPoints;

        for (auto i : reply.net_rx())
        {
            auto value = i.value();
            if (unit == "KB")
                value = value * K_BITE;
            else if (unit == "GB")
                value = value / K_BITE;

            QPointF point(QDateTime::fromTime_t(i.timestamp()).toMSecsSinceEpoch(), value);
            rxPoints.append(point);
        }

        m_netChartForm->updateChart(baseInfo, rxPoints, CHART_SERIES_NAME_NETWORK_RX);
    }
    else  // TX 图表
    {
        QList<QPointF> txPoints;
        for (auto i : reply.net_tx())
        {
            auto value = i.value();
            if (unit == "KB")
                value = value * K_BITE;
            else if (unit == "GB")
                value = value / K_BITE;

            QPointF point(QDateTime::fromTime_t(i.timestamp()).toMSecsSinceEpoch(), value);
            txPoints.append(point);
        }

        m_netChartForm->updateChart(baseInfo, txPoints, CHART_SERIES_NAME_NETWORK_TX);
    }
}

QString MonitorContent::timeParticleTitleForInterval(int intervalMinutes) const
{
    // 避免 interval 为 0 时出现「时间粒子密度（0分钟/0小时）」
    int safeInterval = qMax(intervalMinutes, 1);
    if (safeInterval >= 60 && safeInterval % 60 == 0)
        return tr("Time particle density(%1 hour)").arg(safeInterval / 60);
    return tr("Time particle density(%1 minute)").arg(safeInterval);
}

void MonitorContent::onCycleChanged(int index)
{
    ui->widget_date_selete->hide();
    ui->btn_apply->hide();
    int cycle = ui->cb_select_cycle->currentIndex();
    QDateTime currDate = QDateTime::currentDateTime();  // 获取当前时间
    QDateTime startDate;
    if (cycle == CHART_CYCLE_CUSTOM)
    {
        ui->widget_date_selete->show();
        ui->btn_apply->show();
    }
    else
    {
        switch (cycle)
        {
        case CHART_CYCLE_TEN_MINUTE:
            startDate = currDate.addSecs(-(60 * 10));
            m_xFormat = "dd hh:mm";
            m_xStart = startDate;
            m_xEnd = currDate;
            m_xInterval = 1;
            m_xTitle = timeParticleTitleForInterval(m_xInterval);
            break;
        case CHART_CYCLE_ONE_HOUR:
            startDate = currDate.addSecs(-(60 * 60));
            m_xFormat = "dd hh:mm";
            m_xStart = startDate;
            m_xEnd = currDate;
            m_xInterval = 1;
            m_xTitle = timeParticleTitleForInterval(m_xInterval);
            break;
        case CHART_CYCLE_ONE_DAY:
            startDate = currDate.addDays(-1);
            m_xFormat = "dd hh:mm";
            m_xStart = startDate;
            m_xEnd = currDate;
            m_xInterval = 1 * 30;
            m_xTitle = timeParticleTitleForInterval(m_xInterval);
            break;
        case CHART_CYCLE_ONE_WEEK:
            startDate = currDate.addDays(-7);
            m_xFormat = "dd hh:mm";
            m_xStart = startDate;
            m_xEnd = currDate;
            m_xInterval = 1 * 60;
            m_xTitle = timeParticleTitleForInterval(m_xInterval);
            break;
        default:
            break;
        }
        Container::getInstance().monitorHistory(m_objId, m_nodeId, m_xStart.toSecsSinceEpoch(), m_xEnd.toSecsSinceEpoch(), qMax(m_xInterval, 1), m_containerId);
    }
}

void MonitorContent::popupStartDatePicker()
{
    QPoint point = ui->btn_start->mapToGlobal(QPoint(0, 0));
    m_datePicker->move(QPoint(point.x(), point.y() + 35));
    m_datePicker->showDatePicker(CALENDAR_TYPE_START);
    m_datePicker->show();
}

void MonitorContent::popupEndDatePicker()
{
    QPoint point = ui->btn_end->mapToGlobal(QPoint(0, 0));
    m_datePicker->move(QPoint(point.x(), point.y() + 35));
    m_datePicker->showDatePicker(CALENDAR_TYPE_END);
    m_datePicker->show();
}

void MonitorContent::applyDatePicker()
{
    m_xFormat = "dd hh:mm";
    m_xStart = m_datePicker->getStartDate();
    m_xEnd = m_datePicker->getEndDate();
    m_xInterval = 1 * 60;
    m_xTitle = timeParticleTitleForInterval(m_xInterval);
    Container::getInstance().monitorHistory(m_objId, m_nodeId, m_xStart.toSecsSinceEpoch(), m_xEnd.toSecsSinceEpoch(), qMax(m_xInterval, 1), m_containerId);
}

void MonitorContent::getMonitorHistoryResult(const QString objID, const QPair<grpc::Status, container::MonitorHistoryReply> &reply)
{
    if (m_objId != objID)
        return;

    if (!reply.first.ok())
    {
        KLOG_WARNING() << "Get monitor history result failed: " << reply.first.error_message().data();
        return;
    }

    auto cpuLimit = reply.second.rsc_limit().cpu_limit();
    auto memoryLimit = reply.second.rsc_limit().memory_limit();

    ChartInfo chartInfo;
    chartInfo.xFormat = m_xFormat;
    chartInfo.xTitle = m_xTitle;
    chartInfo.xStart = m_xStart;
    chartInfo.xEnd = m_xEnd;

    // 处理CPU使用量数据
    processCPUUsage(reply.second, chartInfo, cpuLimit);

    // 处理内存使用量数据
    processMemoryUsage(reply.second, chartInfo, memoryLimit);

    // 处理磁盘使用量数据
    processDiskUsage(reply.second, chartInfo);

    // 处理接收/发送网络吞吐量（双序列共用 Y 轴；有 RX 时轴范围须合并 TX，避免 TX 冲出坐标轴）
    bool hasNetRx = false;

    ChartInfo netChartInfo = chartInfo;
    netChartInfo.yFormat = "%0.2f";
    QString unit;

    if (reply.second.net_rx_size() <= 0)
    {
        m_netChartForm->clearChart(CHART_SERIES_NAME_NETWORK_RX);
    }
    else
    {
        hasNetRx = true;

        double maxVal = 0.0;
        double minVal = 0.0;

        for (auto i : reply.second.net_rx())
        {
            double value = i.value();
            maxVal = qMax(maxVal, value);
            minVal = qMin(minVal, value);
        }
        // 两路同图：仅用 RX 定轴会导致 TX 峰值更大时越界
        if (reply.second.net_tx_size() > 0)
        {
            for (auto i : reply.second.net_tx())
            {
                double value = i.value();
                maxVal = qMax(maxVal, value);
                minVal = qMin(minVal, value);
            }
        }

        handleYValue(minVal, maxVal, unit);

        if (maxVal == 0)
        {
            netChartInfo.yStart = 0;
            netChartInfo.yEnd = 10;
        }
        else
        {
            netChartInfo.yStart = minVal;
            netChartInfo.yEnd = maxVal;
        }

        netChartInfo.yTitle = tr("Network throughput (unit %1)").arg(unit);
        processNetworkUsage(reply.second, netChartInfo, unit, CHART_SERIES_NAME_NETWORK_RX);
    }

    if (reply.second.net_tx_size() <= 0)
    {
        m_netChartForm->clearChart(CHART_SERIES_NAME_NETWORK_TX);
    }
    else
    {
        if (hasNetRx)
        {
            processNetworkUsage(reply.second, netChartInfo, unit, CHART_SERIES_NAME_NETWORK_TX);
        }
        else
        {
            double maxVal = 0.0;
            double minVal = 0.0;

            for (auto i : reply.second.net_tx())
            {
                double value = i.value();
                maxVal = qMax(maxVal, value);
                minVal = qMin(minVal, value);
            }

            handleYValue(minVal, maxVal, unit);

            if (maxVal == 0)
            {
                netChartInfo.yStart = 0;
                netChartInfo.yEnd = 10;
            }
            else
            {
                netChartInfo.yStart = minVal;
                netChartInfo.yEnd = maxVal;
            }

            netChartInfo.yTitle = tr("Network throughput (unit %1)").arg(unit);
            processNetworkUsage(reply.second, netChartInfo, unit, CHART_SERIES_NAME_NETWORK_TX);
        }
    }
}

bool MonitorContent::eventFilter(QObject *watched, QEvent *event)
{
    QResizeEvent *e = static_cast<QResizeEvent *>(event);
    if (watched == ui->widget_forms && e->type() == QEvent::Resize)
    {
        int height = m_flowLayout->heightForWidth(e->size().width());
        int w = e->size().width();
        if (height <= this->height())
            ui->widget_forms->resize(w, height);
        return true;
    }
    return false;
}
