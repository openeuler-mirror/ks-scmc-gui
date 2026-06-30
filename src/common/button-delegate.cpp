/**
 * @file          /ks-scmc-gui/src/common/button-delegate.cpp
 * @brief
 * @author        yuanxing <yuanxing@kylinos.com>
 * @copyright (c) 2022 KylinSec. All rights reserved.
 */
#include "button-delegate.h"
#include <kiran-log/qt5-log-i.h>
#include <QApplication>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QToolTip>
#include "def.h"
#define BUTTON_WIDTH 16
#define BUTTON_HEIGHT 16
#define BUTTON_SPACE 12
#define BUTTON_TOP 22

#define TEXT_WIDTH 32
#define TEXT_HEIGHT 16
#define TEXT_SPACE 8
#define TEXT_TOP 22

namespace {
const QColor kActionBtnEnabledColor(46, 179, 255);
const QColor kActionBtnDisabledColor(145, 145, 145);

bool rowActionsHidden(const QAbstractItemModel *model, const QModelIndex &index)
{
    if (!model || index.row() < 0)
        return false;
    const QModelIndex nameIdx = model->index(index.row(), 1);
    const QVariant rowData = nameIdx.data(Qt::UserRole + 1);
    if (!rowData.canConvert<QVariantMap>())
        return false;
    return rowData.toMap().value(HIDE_ACTIONS).toBool();
}

bool rowContainerAppRunning(const QAbstractItemModel *model, int row)
{
    if (!model || row < 0)
        return false;
    const QModelIndex nameIdx = model->index(row, 1);
    const QVariant rowData = nameIdx.data(Qt::UserRole + 1);
    if (!rowData.canConvert<QVariantMap>())
        return false;
    return rowData.toMap().value(CONTAINER_APP_IS_RUNNING).toBool();
}

bool isAppRunStopActionDisabled(ACTION_BUTTON_TYPE type, bool isRunning)
{
    switch (type)
    {
    case ACTION_BUTTON_TYPE_APP_RUN:
        return isRunning;
    case ACTION_BUTTON_TYPE_APP_STOP:
        return !isRunning;
    default:
        return false;
    }
}

bool isIconActionPath(const QString &actionKey)
{
    return actionKey.startsWith(QLatin1String(":/"));
}

bool isTextActionButton(ACTION_BUTTON_TYPE type, const QString &actionKey)
{
    if (isIconActionPath(actionKey))
        return false;

    switch (type)
    {
    case ACTION_BUTTON_TYPE_IMAGE_PASS:
    case ACTION_BUTTON_TYPE_IMAGE_REFUSE:
    case ACTION_BUTTON_TYPE_BACKUP_RESUME:
    case ACTION_BUTTON_TYPE_BACKUP_UPDATE:
    case ACTION_BUTTON_TYPE_BACKUP_EXPORT:
    case ACTION_BUTTON_TYPE_BACKUP_REMOVE:
    case ACTION_BUTTON_TYPE_WARN_READ:
    case ACTION_BUTTON_TYPE_WARN_IGNORE:
    case ACTION_BUTTON_TYPE_APP_RUN:
    case ACTION_BUTTON_TYPE_APP_STOP:
    case ACTION_BUTTON_TYPE_EDIT:
    case ACTION_BUTTON_TYPE_DELETE:
    case ACTION_BUTTON_TYPE_USER_EDIT:
    case ACTION_BUTTON_TYPE_USER_DELETE:
        return true;
    default:
        return false;
    }
}

bool isDangerTextActionButton(ACTION_BUTTON_TYPE type)
{
    return type == ACTION_BUTTON_TYPE_IMAGE_REFUSE || type == ACTION_BUTTON_TYPE_WARN_IGNORE;
}
}  // namespace

#define MENU_CONTAINER_RUN QObject::tr("Run")
#define MENU_CONTAINER_STOP QObject::tr("Stop")
#define MENU_CONTAINER_RESTART QObject::tr("Restart")
#define MENU_CONTAINER_GENERATE_TEMPLATE QObject::tr("Generate template")
#define MENU_CONTAINER_UPDATE_IMAGE_VERSION QObject::tr("Update Image Version")

ButtonDelegate::ButtonDelegate(QMap<ACTION_BUTTON_TYPE, QPair<QString, QString>> btnInfo, QObject *parent)
    : QStyledItemDelegate(parent),
      m_btnInfo(btnInfo),
      m_menu(nullptr),
      m_actRun(nullptr),
      m_actStop(nullptr),
      m_actRestart(nullptr)
{
    if (m_btnInfo.contains(ACTION_BUTTON_TYPE_MENU))
    {
        m_menu = new QMenu();
        QFont font = m_menu->font();
        font.setPixelSize(12);
        m_menu->setFont(font);
        m_menu->setObjectName("moreInTableMenu");
        m_actRun = m_menu->addAction(MENU_CONTAINER_RUN);
        m_actStop = m_menu->addAction(MENU_CONTAINER_STOP);
        m_actRestart = m_menu->addAction(MENU_CONTAINER_RESTART);
        m_menu->addAction(MENU_CONTAINER_GENERATE_TEMPLATE);
        m_menu->addAction(MENU_CONTAINER_UPDATE_IMAGE_VERSION);
        connect(m_menu, &QMenu::triggered, this, &ButtonDelegate::onActTriggered);
    }
}

ButtonDelegate::~ButtonDelegate()
{
    if (m_menu)
    {
        delete m_menu;
        m_menu = nullptr;
    }
}

void ButtonDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    painter->save();

    if (rowActionsHidden(index.model(), index))
    {
        painter->restore();
        QStyledItemDelegate::paint(painter, option, index);
        return;
    }

    int count = 0;
    QStyleOptionViewItem viewOption(option);
    initStyleOption(&viewOption, index);

    const bool isRunning = rowContainerAppRunning(index.model(), index.row());
    QMap<ACTION_BUTTON_TYPE, QPair<QString, QString>>::const_iterator i = m_btnInfo.constBegin();
    while (i != m_btnInfo.constEnd())
    {
        // 绘制按钮
        QRect btnRect = QRect(option.rect.x() + BUTTON_SPACE + count * BUTTON_WIDTH + count * BUTTON_SPACE, option.rect.y() + BUTTON_TOP, BUTTON_WIDTH, BUTTON_HEIGHT);
        QRect btnTextRect = QRect(option.rect.x() + TEXT_SPACE + TEXT_SPACE * count + count * TEXT_WIDTH, option.rect.y() + TEXT_TOP, TEXT_WIDTH, TEXT_HEIGHT);

        QFont font;
        font.setPixelSize(14);
        painter->setFont(font);
        if (isTextActionButton(i.value().second))
        {
            const bool disabled = isAppRunStopActionDisabled(i.key(), isRunning);
            painter->setPen(disabled ? kActionBtnDisabledColor : kActionBtnEnabledColor);
            QApplication::style()->drawItemText(painter, btnTextRect, Qt::AlignHCenter | Qt::AlignVCenter, viewOption.palette, true, i.value().first);
        }
        else if (i.value().second == tr("Refuse") ||
                 i.value().second == tr("Ignore"))
        {
            painter->setPen(QColor(211, 0, 0));
            QApplication::style()->drawItemText(painter, btnTextRect, Qt::AlignHCenter | Qt::AlignVCenter, viewOption.palette, true, i.value().first);
        }
        else
        {
            QPixmap pixBtn;
            pixBtn.load(i.value().second);
            QApplication::style()->drawItemPixmap(painter, btnRect, Qt::AlignHCenter | Qt::AlignVCenter, pixBtn);
        }
        ++i;
        count++;
    }
    painter->restore();
    QStyledItemDelegate::paint(painter, viewOption, index);
}

bool ButtonDelegate::editorEvent(QEvent *event, QAbstractItemModel *model, const QStyleOptionViewItem &option, const QModelIndex &index)
{
    if (rowActionsHidden(model, index))
        return false;

    Q_UNUSED(model);
    Q_UNUSED(index);
    QMouseEvent *pEvent = static_cast<QMouseEvent *>(event);
    QApplication::restoreOverrideCursor();
    int count = 0;

    const bool isRunning = rowContainerAppRunning(model, index.row());
    QMap<ACTION_BUTTON_TYPE, QPair<QString, QString>>::const_iterator i = m_btnInfo.constBegin();
    while (i != m_btnInfo.constEnd())
    {
        // 绘制按钮
        QRect btnRect;
        if (i.value().second == tr("Refuse") ||
            i.value().second == tr("Pass") ||
            i.value().second == tr("Resume") ||
            i.value().second == tr("Update") ||
            i.value().second == tr("Remove") ||
            i.value().second == tr("Readed") ||
            i.value().second == tr("Ignore") ||
            i.value().second == tr("Export") ||
            i.value().second == tr("Run") ||
            i.value().second == tr("Stop") ||
            i.value().second == tr("Edit") ||
            i.value().second == tr("Delete"))
            btnRect = QRect(option.rect.x() + TEXT_SPACE + TEXT_SPACE * count + count * TEXT_WIDTH, option.rect.y() + TEXT_TOP, TEXT_WIDTH, TEXT_HEIGHT);
        else
        {
            btnRect = QRect(option.rect.x() + BUTTON_SPACE + count * BUTTON_WIDTH + count * BUTTON_SPACE, option.rect.y() + BUTTON_TOP, BUTTON_WIDTH, BUTTON_HEIGHT);
        }
        const bool disabled = isAppRunStopActionDisabled(i.key(), isRunning);
        // 鼠标位于按钮之上
        if (!btnRect.contains(pEvent->pos()))
        {
            ++i;
            count++;
            continue;
        }
        switch (event->type())
        {
        // 鼠标滑过
        case QEvent::MouseMove:
        {
            if (disabled)
                break;
            // 设置鼠标样式为手型
            QApplication::setOverrideCursor(Qt::PointingHandCursor);

            QToolTip::showText(pEvent->globalPos(), i.value().first);
            QPalette palette;
            palette.setColor(QPalette::Inactive, QPalette::ToolTipBase, QColor("#ffffff"));
            palette.setColor(QPalette::Inactive, QPalette::ToolTipText, QColor("#000000"));
            QToolTip::setPalette(palette);
            break;
        }
        // 鼠标按下
        case QEvent::MouseButtonPress:
        {
            break;
        }
        // 鼠标释放
        case QEvent::MouseButtonRelease:
        {
            if (disabled)
                break;
            switch (i.key())
            {
            case ACTION_BUTTON_TYPE_APP:
            {
                emit sigApp(index.row());
                break;
            }
            case ACTION_BUTTON_TYPE_APP_RUN:
            {
                emit sigAppRun(index.row());
                break;
            }
            case ACTION_BUTTON_TYPE_APP_STOP:
            {
                emit sigAppStop(index.row());
                break;
            }
            case ACTION_BUTTON_TYPE_MONITOR:
            {
                emit sigMonitor(index.row());
                break;
            }
            case ACTION_BUTTON_TYPE_EDIT:
            {
                emit sigEdit(index.row());
                break;
            }
            case ACTION_BUTTON_TYPE_TERINAL:
            {
                emit sigTerminal(index.row());
                break;
            }
            case ACTION_BUTTON_TYPE_DELETE:
            {
                emit sigdelete(index.row());
                break;
            }
            case ACTION_BUTTON_TYPE_IMAGE_REFUSE:
            {
                emit sigImageRefuse(index.row());
                break;
            }
            case ACTION_BUTTON_TYPE_IMAGE_PASS:
            {
                emit sigImagePass(index.row());
                break;
            }
            case ACTION_BUTTON_TYPE_BACKUP_RESUME:
            {
                emit sigBackupResume(index.row());
                break;
            }
            case ACTION_BUTTON_TYPE_BACKUP_UPDATE:
            {
                emit sigBackupUpdate(index.row());
                break;
            }
            case ACTION_BUTTON_TYPE_BACKUP_REMOVE:
            {
                emit sigBackupRemove(index.row());
                break;
            }
            case ACTION_BUTTON_TYPE_BACKUP_EXPORT:
            {
                emit sigBackupExport(index.row());
                break;
            }
            case ACTION_BUTTON_TYPE_WARN_READ:
            {
                emit sigWarnRead(index.row());
                break;
            }
            case ACTION_BUTTON_TYPE_WARN_IGNORE:
            {
                emit sigWarnIgnore(index.row());
                break;
            }
            case ACTION_BUTTON_TYPE_MENU:
            {
                if (m_menu)
                {
                    m_index = index;
                    updateContainerMenuActions(model, index.row());
                    QPoint point(QCursor::pos().x() + 10, QCursor::pos().y());
                    m_menu->popup(point);
                }
                break;
            }
            case ACTION_BUTTON_TYPE_USER_DELETE:
            {
                emit sigUserDelete(index.row());
                break;
            }
            case ACTION_BUTTON_TYPE_USER_EDIT:
            {
                emit sigUserEdit(index.row());
                break;
            }
            default:
                break;
            }
        }
        default:
            break;
        }
        count++;
        ++i;
    }
    return QStyledItemDelegate::editorEvent(event, model, option, index);
}

void ButtonDelegate::updateContainerMenuActions(const QAbstractItemModel *model, int row)
{
    if (!m_actRun || !m_actStop || !m_actRestart)
        return;

    bool isRunning = false;
    if (model && row >= 0)
    {
        const QModelIndex nameIdx = model->index(row, 1);
        const QVariant rowData = nameIdx.data(Qt::UserRole + 1);
        if (rowData.canConvert<QMap<QString, QVariant>>())
        {
            const QMap<QString, QVariant> infoMap = rowData.value<QMap<QString, QVariant>>();
            isRunning = infoMap.value(CONTAINER_STATUS).toString() == QLatin1String("running");
        }
    }

    m_actRun->setEnabled(!isRunning);
    m_actStop->setEnabled(isRunning);
    m_actRestart->setEnabled(isRunning);
}

void ButtonDelegate::onActTriggered(QAction *act)
{
    if (act->text() == MENU_CONTAINER_RUN)
        emit sigActRun(m_index);
    else if (act->text() == MENU_CONTAINER_STOP)
        emit sigActStop(m_index);
    else if (act->text() == MENU_CONTAINER_RESTART)
        emit sigActRestart(m_index);
    else if (act->text() == MENU_CONTAINER_GENERATE_TEMPLATE)
        emit sigActGenerateTemp(m_index);
    else if (act->text() == MENU_CONTAINER_UPDATE_IMAGE_VERSION)
        emit sigActUpdateImage(m_index);
}
