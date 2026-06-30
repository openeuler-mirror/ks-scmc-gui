/**
 * @file          /ks-scmc-gui/src/common/config-view.cpp
 * @brief
 * @author        yuanxing <yuanxing@kylinos.com>
 * @copyright (c) 2022 KylinSec. All rights reserved.
 */
#include "config-view.h"
#include <kiran-log/qt5-log-i.h>
#include <QTableView>
#include "common/message-dialog.h"
#include "config-group.h"
#include "config-operate-widget.h"

namespace {
QTableView *tableViewFromWidget(QWidget *widget)
{
    for (QWidget *w = widget; w; w = w->parentWidget())
    {
        if (auto *view = qobject_cast<QTableView *>(w))
            return view;
    }
    return nullptr;
}

void syncLineEditToolTip(QLineEdit *edit)
{
    if (edit)
        edit->setToolTip(edit->text());
}
}  // namespace

ConfigView::ConfigView(Qt::Orientation orientation, QWidget *parent) : QHeaderView(orientation, parent)
{
}

ConfigDelegate::ConfigDelegate(ConfigTableType whichTable, bool editContainer, QWidget *parent) : QStyledItemDelegate(parent),
                                                                                                  m_nWidth(25),
                                                                                                  m_nHeight(25),
                                                                                                  m_ChooseTable(whichTable),
                                                                                                  m_editContainer(editContainer)
{
    m_listPage.reserve(10);
    m_listMode << tr("ReadWrite")
               << tr("ReadOnly");
    m_buildIn << "KS_SCMC_UUID"
              << "XAUTHORITY"
              << "DISPLAY"
              << "/tmp/.X11-unix"
              << "/tmp/.xauth";
}

ConfigDelegate::~ConfigDelegate()
{
    dealMemberVar();
}

bool ConfigDelegate::isBuiltInItem(const QModelIndex &index) const
{
    const QModelIndex firstCol = index.sibling(index.row(), FIRST_COLUMN_HEADER);
    const QString key = index.model()->data(firstCol, Qt::EditRole).toString();
    return m_buildIn.indexOf(key) != -1;
}

static const char *kDisabledLineEditStyle =
    "QLineEdit:disabled{background-color:#F0F0F0;color:#909399;border:1px solid #E4E7ED;}";

QWidget *ConfigDelegate::createEditor(QWidget *parent, const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    Q_UNUSED(option);
    const int &row = index.row();
    int curPage = 0;
    if (m_editContainer)
    {
        // 刚点开编辑容器时会填新数据进去，但m_listPage没有更新，在此处更新
        if (m_listPage.size() <= row)
        {
            m_listPage.insert(row, 1);
            KLOG_DEBUG() << "edit container init page, pages:" << m_listPage.size() << "row:" << row;
        }
    }

    const bool builtIn = isBuiltInItem(index);

    if (m_listPage.size() > row)
        curPage = m_listPage[row];
    if (builtIn)
        curPage = 1;

    if (index.column() == FIRST_COLUMN_HEADER || index.column() == SECOND_COLUMN_HEADER)
    {
        QSharedPointer<QLineEdit> pEdit(new QLineEdit(parent));
        pEdit->setMaxLength(4096);
        pEdit->setFocus();
        if (index.column() == FIRST_COLUMN_HEADER)
            m_pEditFirst.append(pEdit);
        else
            m_pEditSecond.append(pEdit);
        if (curPage || builtIn)
            pEdit->setDisabled(true);
        if (builtIn)
            pEdit->setStyleSheet(kDisabledLineEditStyle);
        else
            pEdit->setStyleSheet("QLineEdit{border:1px solid #E4E7ED;}");
        QLineEdit *edit = pEdit.data();
        connect(edit, &QLineEdit::textChanged, edit, [edit](const QString &) { syncLineEditToolTip(edit); });
        syncLineEditToolTip(edit);
        return edit;
    }
    else if (index.column() == THIRD_COLUMN_HEADER)
    {
        QSharedPointer<QComboBox> pBox(new QComboBox(parent));
        for (int i = 0; i < m_listMode.count(); ++i)
        {
            pBox->addItem(m_listMode[i]);
        }
        pBox->setItemDelegate(new QStyledItemDelegate(parent));
        m_pComboBoxMode.append(pBox);
        if (curPage || builtIn)
            pBox->setDisabled(true);
        return pBox.data();
    }
    else if (index.column() == OPERATE_HEADER)
    {
        ConfigOperateWidget *pWidget = new ConfigOperateWidget(row, curPage, parent);
        if (builtIn)
            pWidget->setBuiltInMode(true);
        dealOperateSig(pWidget);
        // pWidget->setFocus();
        return pWidget;
    }

    return nullptr;
}

void ConfigDelegate::setEditorData(QWidget *editor, const QModelIndex &index) const
{
    Q_UNUSED(editor);
    int Curcolumn = index.column();
    if (Curcolumn == FIRST_COLUMN_HEADER || Curcolumn == SECOND_COLUMN_HEADER)
    {
        QLineEdit *pEdit = static_cast<QLineEdit *>(editor);
        pEdit->setText(index.model()->data(index, Qt::EditRole).toString());
    }
    else if (Curcolumn == THIRD_COLUMN_HEADER)
    {
        int value = index.model()->data(index, Qt::EditRole).toInt();
        QComboBox *pBox = static_cast<QComboBox *>(editor);
        pBox->setCurrentIndex(value);
    }
}

void ConfigDelegate::setModelData(QWidget *editor, QAbstractItemModel *model, const QModelIndex &index) const
{
    int Curcolumn = index.column();
    if (Curcolumn == FIRST_COLUMN_HEADER || Curcolumn == SECOND_COLUMN_HEADER)
    {
        QLineEdit *pEdit = static_cast<QLineEdit *>(editor);
        model->setData(index, pEdit->text(), Qt::EditRole);
    }
    else if (Curcolumn == THIRD_COLUMN_HEADER)
    {
        QComboBox *pBox = static_cast<QComboBox *>(editor);
        model->setData(index, pBox->currentIndex(), Qt::EditRole);
    }
}

void ConfigDelegate::updateEditorGeometry(QWidget *editor, const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    Q_UNUSED(index);
    editor->setGeometry(option.rect);
}

void ConfigDelegate::dealOperateSig(const ConfigOperateWidget *pWidget) const
{
    connect(pWidget, SIGNAL(sendSaveSig(ConfigOperateWidget *)), this, SLOT(sendSaveSlot(ConfigOperateWidget *)));
    connect(pWidget, SIGNAL(sendEditSig(ConfigOperateWidget *)), this, SLOT(sendEditSlot(ConfigOperateWidget *)));
    connect(pWidget, SIGNAL(sendAddSig(ConfigOperateWidget *)), this, SLOT(sendAddSlot(ConfigOperateWidget *)));
    connect(pWidget, SIGNAL(sendDeleteSig(ConfigOperateWidget *)), this, SLOT(sendDeleteSlot(ConfigOperateWidget *)));
}

void ConfigDelegate::dealMemberVar()
{
    foreach (QSharedPointer<QLineEdit> pEdit, m_pEditFirst)
    {
        if (pEdit)
        {
            m_pEditFirst.removeOne(pEdit);
        }
    }

    foreach (QSharedPointer<QLineEdit> pEdit, m_pEditSecond)
    {
        if (pEdit)
        {
            m_pEditSecond.removeOne(pEdit);
        }
    }

    foreach (QSharedPointer<QComboBox> pBox, m_pComboBoxMode)
    {
        if (pBox)
        {
            m_pComboBoxMode.removeOne(pBox);
        }
    }
}

void ConfigDelegate::sendSaveSlot(ConfigOperateWidget *pCurWidget)
{
    int row = pCurWidget->getCurRow();
    if (m_pEditFirst.size() <= row || m_pEditSecond.size() <= row)
        return;

    if (m_pEditFirst[row]->text().isEmpty() && !m_pEditSecond[row]->text().isEmpty())
    {
        QString str = tr("Please enter variable name");
        if (CONFIG_TABLE_TYPE_VOLUMES == m_ChooseTable)
            str = tr("Please enter container path");
        MessageDialog::message(tr("Save Data"),
                               tr("Data is empty!"),
                               str,
                               ":/images/warning.svg",
                               MessageDialog::StandardButton::Ok);
        return;
    }
    if (CONFIG_TABLE_TYPE_VOLUMES == m_ChooseTable && m_pEditSecond[row]->text().isEmpty() && !m_pEditFirst[row]->text().isEmpty())
    {
        QString str = tr("Please enter host path");
        MessageDialog::message(tr("Save Data"),
                               tr("Data is empty!"),
                               str,
                               ":/images/warning.svg",
                               MessageDialog::StandardButton::Ok);
        return;
    }

    if (QTableView *tableView = tableViewFromWidget(pCurWidget))
    {
        if (QAbstractItemModel *model = tableView->model())
        {
            if (m_pEditFirst.size() > row)
                model->setData(model->index(row, FIRST_COLUMN_HEADER), m_pEditFirst[row]->text(), Qt::EditRole);
            if (m_pEditSecond.size() > row)
                model->setData(model->index(row, SECOND_COLUMN_HEADER), m_pEditSecond[row]->text(), Qt::EditRole);
            if (m_pComboBoxMode.size() > row)
                model->setData(model->index(row, THIRD_COLUMN_HEADER), m_pComboBoxMode[row]->currentIndex(), Qt::EditRole);
        }
    }

    pCurWidget->setPage(1);
    if (m_pEditFirst.size() > row)
    {
        syncLineEditToolTip(m_pEditFirst[row].data());
        m_pEditFirst[row]->setDisabled(true);
    }
    if (m_pEditSecond.size() > row)
    {
        syncLineEditToolTip(m_pEditSecond[row].data());
        m_pEditSecond[row]->setDisabled(true);
    }
    if (m_pComboBoxMode.size() > row)
        m_pComboBoxMode[row]->setDisabled(true);

    if (m_listPage.size() <= row)
        m_listPage.insert(row, pCurWidget->getCurPage());
    else
        m_listPage[row] = pCurWidget->getCurPage();

    emit sendSaveSig(row);
}

void ConfigDelegate::sendEditSlot(ConfigOperateWidget *pCurWidget)
{
    int row = pCurWidget->getCurRow();
    KLOG_DEBUG() << "row:" << row << ", var:" << m_pEditFirst.size() << ", val:" << m_pEditSecond.size();

    if (m_pEditFirst.size() <= row || m_buildIn.indexOf(m_pEditFirst[row]->text()) != -1)
        return;

    pCurWidget->setPage(0);
    m_pEditFirst[row]->setDisabled(false);
    m_pEditSecond[row]->setDisabled(false);

    if (m_pComboBoxMode.size() > row)
        m_pComboBoxMode[row]->setDisabled(false);

    if (m_listPage.size() <= row)
        m_listPage.insert(row, pCurWidget->getCurPage());
    else
        m_listPage.replace(row, pCurWidget->getCurPage());

    emit sendEditSig(row);
}

void ConfigDelegate::sendAddSlot(ConfigOperateWidget *pCurWidget)
{
    int row = pCurWidget->getCurRow();
    dealMemberVar();
    m_listPage.insert(row + 1, 0);
    emit sendAddSig(row);
}

void ConfigDelegate::sendDeleteSlot(ConfigOperateWidget *pCurWidget)
{
    int row = pCurWidget->getCurRow();

    if (m_pEditFirst.size() <= row || m_buildIn.indexOf(m_pEditFirst[row]->text()) != -1)
        return;

    // 最后一行，清空数据
    if (m_listPage.size() == 1 || m_pEditFirst.size() == 1 || m_pComboBoxMode.size() == 1)
    {
        m_pEditFirst[row]->clear();
        m_pEditSecond[row]->clear();
        if (m_pComboBoxMode.size() > row)
            m_pComboBoxMode[row]->setCurrentIndex(1);  // 默认只读

        // 发送信号让 ConfigTable 处理模型更新
        emit sendDeleteSig(row);

        return;
    }

    dealMemberVar();
    m_listPage.removeAt(row);
    emit sendDeleteSig(row);
}
