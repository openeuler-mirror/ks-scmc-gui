/**
 * @file          /ks-scmc-gui/src/pages/container/advanced-configuration/envs-conf-tab.cpp
 * @brief
 * @author        yuanxing <yuanxing@kylinos.com>
 * @copyright (c) 2022 KylinSec. All rights reserved.
 */
#include "envs-conf-tab.h"
#include <kiran-log/qt5-log-i.h>
#include <QVBoxLayout>
#include "common/message-dialog.h"
#include "ui_envs-conf-tab.h"
EnvsConfTab::EnvsConfTab(QWidget *parent) : QWidget(parent),
                                            ui(new Ui::EnvsConfTab),
                                            m_configTable(nullptr)
{
    ui->setupUi(this);
    initUI();
}

EnvsConfTab::~EnvsConfTab()
{
    delete ui;
}

bool EnvsConfTab::getEnvInfo(container::ContainerConfigs *cntrCfg, QString &errMsg)
{
    if (cntrCfg)
    {
        auto envs = cntrCfg->mutable_envs();
        envs->Clear();
        auto itemList = m_configTable->getAllData();

        // 先构建环境变量映射表，用于展开变量引用
        QMap<QString, QString> envMap;
        for (int i = 0; i < itemList.size(); ++i)
        {
            auto item = itemList[i];
            auto key = item->m_firstColVal;
            auto value = item->m_secondColVal;

            if (key.isEmpty())
            {
                if (!value.isEmpty())
                {
                    errMsg = tr("Please improve the contents in Env table!");
                    return false;
                }
                else
                    continue;
            }

            // 展开环境变量值
            QString expandedValue = value;
            QRegExp envVarRegex("\\$([a-zA-Z_][a-zA-Z0-9_]*)");
            int pos = 0;
            while ((pos = envVarRegex.indexIn(expandedValue, pos)) != -1)
            {
                QString varName = envVarRegex.cap(1);
                if (envMap.contains(varName))
                {
                    QString varValue = envMap[varName];
                    expandedValue.replace(pos, envVarRegex.matchedLength(), varValue);
                    pos += varValue.length();
                }
                else
                {
                    pos += envVarRegex.matchedLength();
                }
            }

            // 将展开后的值添加到映射表中
            envMap[key] = expandedValue;

            KLOG_DEBUG() << "Env key:" << key
                         << "Env value:" << value
                         << "Expanded value:" << expandedValue;

            auto *envVar = envs->Add();
            envVar->set_key(key.toStdString());
            envVar->set_value(expandedValue.toStdString());
        }
        return true;
    }
    else
    {
        errMsg = tr("The container config arg is error.");
        return false;
    }
}

bool EnvsConfTab::getEnvInfo(container::UpdateRequest *req, QString &errMsg)
{
    if (req)
    {
        auto envs = req->mutable_envs();
        envs->Clear();
        auto itemList = m_configTable->getAllData();

        // 先构建环境变量映射表，用于展开变量引用
        QMap<QString, QString> envMap;
        for (int i = 0; i < itemList.size(); ++i)
        {
            auto item = itemList[i];
            auto key = item->m_firstColVal;
            auto value = item->m_secondColVal;

            if (key.isEmpty())
            {
                if (!value.isEmpty())
                {
                    errMsg = tr("Please improve the contents in Env table!");
                    return false;
                }
                else
                    continue;
            }

            // 展开环境变量值
            QString expandedValue = value;
            QRegExp envVarRegex("\\$([a-zA-Z_][a-zA-Z0-9_]*)");
            int pos = 0;
            while ((pos = envVarRegex.indexIn(expandedValue, pos)) != -1)
            {
                QString varName = envVarRegex.cap(1);
                if (envMap.contains(varName))
                {
                    QString varValue = envMap[varName];
                    expandedValue.replace(pos, envVarRegex.matchedLength(), varValue);
                    pos += varValue.length();
                }
                else
                {
                    pos += envVarRegex.matchedLength();
                }
            }

            // 将展开后的值添加到映射表中
            envMap[key] = expandedValue;

            KLOG_DEBUG() << "Env key:" << key
                         << "Env value:" << value
                         << "Expanded value:" << expandedValue;

            auto *envVar = envs->Add();
            envVar->set_key(key.toStdString());
            envVar->set_value(expandedValue.toStdString());
        }
        return true;
    }
    else
    {
        errMsg = tr("The container config arg is error.");
        return false;
    }
}

void EnvsConfTab::setEnvInfo(const container::ContainerConfigs *cfg)
{
    if (m_configTable)
    {
        delete m_configTable;
        m_configTable = nullptr;
    }
    m_configTable = new ConfigTable(CONFIG_TABLE_TYPE_ENV, this);
    this->layout()->addWidget(m_configTable);

    auto envs = cfg->envs();

    QList<QSharedPointer<ModelItem>> itemList;
    for (int i = 0; i < envs.size(); ++i)
    {
        const auto &envVar = envs.Get(i);
        QSharedPointer<ModelItem> pItem(new ModelItem());
        KLOG_DEBUG() << "Env info envVar.key():" << QString::fromStdString(envVar.key()) << "envVar.value():" << QString::fromStdString(envVar.value());
        pItem->m_firstColVal = QString::fromStdString(envVar.key());
        pItem->m_secondColVal = QString::fromStdString(envVar.value());
        itemList.push_back(pItem);
    }

    m_configTable->setData(itemList);
}

void EnvsConfTab::initUI()
{
    m_configTable = new ConfigTable(CONFIG_TABLE_TYPE_ENV, this);
    QVBoxLayout *vLayout = new QVBoxLayout(this);
    vLayout->setMargin(20);
    vLayout->addWidget(m_configTable);
}
