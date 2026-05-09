/**
 * @file          /ks-scmc-gui/src/common/file-dialog-helper.h
 * @brief         QFileDialog 辅助：禁用侧边栏树拖动，避免界面卡死
 */
#ifndef FILE_DIALOG_HELPER_H
#define FILE_DIALOG_HELPER_H

#include <QString>

class QFileDialog;
class QWidget;

namespace FileDialogHelper
{
void setupSafeFileDialog(QFileDialog *dialog);
QString getExistingDirectory(QWidget *parent, const QString &title, const QString &dir = QString());
}

#endif
