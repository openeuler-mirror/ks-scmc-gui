/**
 * @file          src/pages/container/security-configuration/security-level-desc-browser.h
 * @brief         只读富文本说明控件，禁止拖放选中文本以避免模态对话框卡死
 */

#ifndef SECURITY_LEVEL_DESC_BROWSER_H
#define SECURITY_LEVEL_DESC_BROWSER_H

#include <QTextBrowser>

class SecurityLevelDescBrowser : public QTextBrowser
{
public:
    explicit SecurityLevelDescBrowser(QWidget *parent = nullptr);

protected:
    bool viewportEvent(QEvent *event) override;
};

#endif  // SECURITY_LEVEL_DESC_BROWSER_H
