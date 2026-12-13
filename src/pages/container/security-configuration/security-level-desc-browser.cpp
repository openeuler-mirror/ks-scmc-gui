/**
 * @file          src/pages/container/security-configuration/security-level-desc-browser.cpp
 */

#include "security-level-desc-browser.h"
#include <QEvent>
#include <QMouseEvent>

SecurityLevelDescBrowser::SecurityLevelDescBrowser(QWidget *parent)
    : QTextBrowser(parent)
{
    setOpenExternalLinks(false);
    setAcceptDrops(false);
    setTextInteractionFlags(Qt::TextBrowserInteraction);
}

bool SecurityLevelDescBrowser::viewportEvent(QEvent *event)
{
    if (event->type() == QEvent::MouseMove)
    {
        auto *mouseEvent = static_cast<QMouseEvent *>(event);
        if ((mouseEvent->buttons() & Qt::LeftButton) && textCursor().hasSelection())
        {
            return true;
        }
    }
    return QTextBrowser::viewportEvent(event);
}
