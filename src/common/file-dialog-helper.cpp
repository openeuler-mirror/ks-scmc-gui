/**
 * @file          /ks-scmc-gui/src/common/file-dialog-helper.cpp
 * @brief         QFileDialog 辅助：禁用侧边栏树拖动，避免界面卡死
 */
#include "file-dialog-helper.h"

#include <QAbstractItemView>
#include <QDialog>
#include <QFileDialog>
#include <QTimer>
#include <QWidget>

namespace FileDialogHelper
{

static void disableSidebarDrag(QFileDialog *dialog)
{
    if (!dialog)
    {
        return;
    }

    const auto views = dialog->findChildren<QAbstractItemView *>();
    for (QAbstractItemView *view : views)
    {
        view->setDragEnabled(false);
        view->setDragDropMode(QAbstractItemView::NoDragDrop);
        view->setDefaultDropAction(Qt::IgnoreAction);
    }
}

void setupSafeFileDialog(QFileDialog *dialog)
{
    if (!dialog)
    {
        return;
    }

    disableSidebarDrag(dialog);
    // 对话框 show 后子控件才完整创建，延迟再禁用一次以确保生效
    QTimer::singleShot(0, dialog, [dialog]() { disableSidebarDrag(dialog); });
}

QString getExistingDirectory(QWidget *parent, const QString &title, const QString &dir)
{
    QFileDialog dialog(parent);
    dialog.setWindowTitle(title);
    dialog.setDirectory(dir.isEmpty() ? "." : dir);
    dialog.setFileMode(QFileDialog::Directory);
    dialog.setOption(QFileDialog::ShowDirsOnly, true);
    setupSafeFileDialog(&dialog);
    if (dialog.exec() == QDialog::Accepted && !dialog.selectedFiles().isEmpty())
    {
        return dialog.selectedFiles().first();
    }
    return QString();
}

}  // namespace FileDialogHelper
