/**
 * @file          /ks-scmc-gui/src/pages/image/image-list-page.h
 * @brief
 * @author        yuanxing <yuanxing@kylinos.com>
 * @copyright (c) 2022 KylinSec. All rights reserved.
 */
#ifndef IMAGELISTPAGE_H
#define IMAGELISTPAGE_H

#include <QMutex>
#include <QVector>
#include <QWidget>
#include <QTimer>
#include "base/interface/common.h"
#include "base/interface/image.h"
#include "base/interface/node.h"
#include "base/interface/system.h"
#include "image-operate-dialog.h"
#include "table-page.h"

class ImageOperate;
class ImageListPage : public TablePage
{
    Q_OBJECT
public:
    explicit ImageListPage(QWidget *parent = nullptr, bool flag = false,  bool showAuditOperationColumn = true);
    ~ImageListPage();
    void updateInfo(QString keyword = "");                               // 刷新表格
    void setDelRow(const QString type1 = "", const QString type2 = "");  //"Wait for Approve","Rejected","Passed"
    void setCheckBox(bool);

protected:
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;

private:
    void initTable();
    void initButtons();
    void initImageConnect();
    int getImageFileInfo(const QString &fileName, const QString &imageName, const QString &version, QString &strSha256, qint64 &fileSize);
    QString checkImageLegality(const QString &fileName);
    QString parseManifest(const QString &manifestContent, const QStringList &fileList);
    void getImageList(bool showLoading = true);
    void OperateImage(ImageOperateType type);
    bool imageIsTransfering(QString imageName, QString version, QString title);
    QString getRefuseReason(bool *ok);
    int popupAuthDialog(const QString &msgTitle = "");
    qint64 getImageFileSize(const QString &fileName);

private slots:
    void onBtnUpload();
    void onBtnDownload();
    void onBtnUpdate();
    void onBtnRemove();
    void onBtnPass();
    void onBtnRefuse();
    void onBtnPassLabel(int row);
    void onBtnRefuseLabel(int row);

    void setItemToolTip(const QModelIndex &index);

    void uploadSaveSlot(QMap<QString, QString> Info);
    void updateSaveSlot(QMap<QString, QString> Info);
    void downloadSaveSlot(QMap<QString, QString> Info);
    void checkSaveSlot(QMap<QString, QString> Info);

    void getListDBResult(const QString objId, const QPair<grpc::Status, image::ListDBReply> &);
    void getCheckResult(const QString objId, const QPair<grpc::Status, image::ApproveReply> &);
    void getRemoveResult(const QString objId, const QPair<grpc::Status, image::RemoveReply> &);
    void getUploadResult(const QString objId, const QPair<grpc::Status, image::UploadReply> &reply);
    void getUpdateResult(const QString objId, const QPair<grpc::Status, image::UpdateReply> &reply);
    void getDownloadImageResult(const QString objId, const QPair<grpc::Status, downloadImageInfo> &reply);
    void getSecuritySwitchResult(const QString objId, const QPair<grpc::Status, sys::GetSecuritySwitchReply> &reply);
    void getTransferImageFinishedResult(QString name, QString version);
    void getListNodeBeforeUploadResult(const QString objId, const QPair<grpc::Status, node::ListReply> &reply);

signals:
    // void sigTransferImageInfo(ImageTransmissionStatus status, std::string name, std::string version, int rate);
    void sigUpdateAPproveTipSums(int tips = 0);

private:
    QString m_objId;
    ImageOperateDialog *m_pImageOp;
    QStringList m_transferImages = {};
    QMutex m_mutex;
    QVector<QString> is_del_row;
    bool is_init_audit_btn = false;
    bool is_open_checkbox = true;
    bool m_securityOpen;
    QMap<QString, QPair<QString, QString>> m_uploadingImages;
    QTimer *m_timer;
    bool m_listRequestInFlight = false;
    bool m_preserveCheckStateOnNextResult = false;
    bool m_showAuditOperationColumn = true;
    QString m_uploadNodeCheckObjId;
};

#endif  // IMAGELISTPAGE_H
