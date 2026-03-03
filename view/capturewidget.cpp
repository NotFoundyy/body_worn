#pragma execution_character_set("utf-8")

#include "capturewidget.h"

#include "model/camera_preview.h"
#include "model/database_manager.h"
#include "model/ffmpeg_manager.h"

#include <QCameraInfo>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPixmap>
#include <QPushButton>
#include <QSizePolicy>
#include <QThread>
#include <QVBoxLayout>
#include <QDebug>

namespace {
QString cameraPreferredName(const QCameraInfo &info)
{
    const QString desc = info.description().trimmed();
    const QString dev = info.deviceName().trimmed();
    return desc.isEmpty() ? dev : desc;
}

bool ensureCameraAvailable(QWidget *parent)
{
    const auto cameras = QCameraInfo::availableCameras();
    if (cameras.isEmpty()) {
        QMessageBox::warning(parent, "提示", "未检测到摄像头，请检查驱动或连接");
        qWarning() << "未检测到摄像头";
        return false;
    }

    const QString preferred = FfmpegManager::instance().preferredCameraName();
    if (preferred.isEmpty()) {
        const QString name = cameraPreferredName(cameras.front());
        FfmpegManager::instance().setPreferredCameraName(name);
        qDebug() << "未设置摄像头，默认使用:" << name;
    }
    return true;
}
} // namespace

CaptureWidget::CaptureWidget(QWidget *parent)
    : QWidget(parent)
    , m_title(new QLabel("现场拍照", this))
    , m_preview(new QLabel(this))
    , m_status(new QLabel("摄像头准备中...", this))
    , m_back(new QPushButton("返回", this))
    , m_capture(new QPushButton("拍照", this))
    , m_previewWorker(nullptr)
    , m_previewThread(nullptr)
{
    setWindowTitle("现场拍照");
    resize(960, 660);

    const auto resolveIcon = [](const QString &fileName) -> QString {
        QDir appDir(QCoreApplication::applicationDirPath());
        const QStringList roots = {
            appDir.filePath("img"),
            appDir.filePath("../../body-worn/img"),
            appDir.filePath("../img")
        };
        for (const QString &root : roots) {
            QFileInfo info(QDir(root).filePath(fileName));
            if (info.exists()) {
                return info.absoluteFilePath();
            }
        }
        return QString();
    };

    m_title->setObjectName("pageTitle");
    auto *subtitle = new QLabel("实时取景与截图", this);
    subtitle->setObjectName("pageSubtitle");

    auto *headerBar = new QWidget(this);
    headerBar->setObjectName("pageHeader");
    auto *header = new QHBoxLayout(headerBar);
    header->setContentsMargins(16, 10, 16, 10);
    header->setSpacing(12);
    auto *accent = new QLabel(headerBar);
    accent->setObjectName("headerAccent");
    accent->setFixedSize(6, 28);
    header->addWidget(accent);
    auto *headerIcon = new QLabel(headerBar);
    headerIcon->setObjectName("headerIcon");
    headerIcon->setFixedSize(34, 34);
    const QString headerIconPath = resolveIcon("拍照.png");
    if (!headerIconPath.isEmpty()) {
        headerIcon->setPixmap(QPixmap(headerIconPath).scaled(22, 22, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    }
    header->addWidget(headerIcon);
    auto *titleStack = new QVBoxLayout();
    titleStack->setSpacing(2);
    titleStack->addWidget(m_title);
    titleStack->addWidget(subtitle);
    header->addLayout(titleStack);
    header->addStretch(1);

    m_preview->setObjectName("preview");
    m_preview->setAlignment(Qt::AlignCenter);
    m_preview->setMinimumSize(720, 420);
    m_preview->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    m_status->setAlignment(Qt::AlignCenter);
    m_status->setObjectName("statusLabel");

    auto *buttonRow = new QHBoxLayout();
    buttonRow->addStretch(1);
    buttonRow->addWidget(m_capture);
    buttonRow->addSpacing(16);
    buttonRow->addWidget(m_back);
    buttonRow->addStretch(1);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(24, 20, 24, 20);
    layout->setSpacing(14);
    layout->addWidget(headerBar);
    layout->addWidget(m_preview, 1);
    layout->addWidget(m_status);
    layout->addLayout(buttonRow);

    m_capture->setFixedSize(140, 44);
    m_back->setFixedSize(140, 44);
    QFont btnFont = m_capture->font();
    btnFont.setPointSize(11);
    btnFont.setBold(true);
    m_capture->setFont(btnFont);
    m_back->setFont(btnFont);

    m_capture->setObjectName("primaryButton");
    m_back->setObjectName("ghostButton");

    connect(m_back, &QPushButton::clicked, this, [this]() {
        stopPreview();
        qDebug() << "退出现场拍照界面";
        emit backClicked();
    });

    connect(m_capture, &QPushButton::clicked, this, [this]() {
        if (m_lastFrame.isNull()) {
            QMessageBox::warning(this, "提示", "当前没有可用画面");
            DatabaseManager::instance().addOperationLog(-1, "拍照失败", "无可用画面");
            return;
        }
        const QString dirPath = resolvePhotoDir();
        QDir dir(dirPath);
        if (!dir.exists()) {
            dir.mkpath(".");
        }
        const QString name = QString("capture_%1.png").arg(QDateTime::currentDateTime().toString("yyyyMMddhhmmss"));
        const QString filePath = dir.filePath(name);
        //保存截图到本地目录
        if (!m_lastFrame.save(filePath)) {
            QMessageBox::warning(this, "提示", "保存截图失败");
            DatabaseManager::instance().addOperationLog(-1, "拍照失败", filePath);
            return;
        }
        const QString date = QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss");
        if (!DatabaseManager::instance().addSourceRecord(-1, date, "photo", filePath)) {
            QMessageBox::warning(this, "提示", "截图已保存，但写入数据库失败");
            DatabaseManager::instance().addOperationLog(-1, "拍照写入失败", filePath);
            return;
        }
        QMessageBox::information(this, "提示", QString("截图成功：%1").arg(filePath));
        DatabaseManager::instance().addOperationLog(-1, "现场拍照", filePath);
        qDebug() << "现场拍照成功:" << filePath;
    });

    //进入界面后立即启动预览
    startPreview();
    qDebug() << "进入现场拍照界面";
}

CaptureWidget::~CaptureWidget()
{
    stopPreview();
}

void CaptureWidget::startPreview()
{
    if (m_previewThread) {
        return;
    }

    if (!ensureCameraAvailable(this)) {
        m_status->setText("未检测到摄像头");
        return;
    }

    qDebug() << "启动拍照预览线程";
    m_previewWorker = new CameraPreview();
    m_previewWorker->setDeviceName(FfmpegManager::instance().preferredCameraName());
    m_previewThread = new QThread(this);
    m_previewWorker->moveToThread(m_previewThread);

    connect(m_previewThread, &QThread::started, m_previewWorker, &CameraPreview::start);
    connect(m_previewThread, &QThread::finished, m_previewWorker, &QObject::deleteLater);

    connect(m_previewWorker, &CameraPreview::frameReady, this, [this](const QImage &image) {
        updatePreviewFrame(image);
    });
    connect(m_previewWorker, &CameraPreview::errorOccurred, this, [this](const QString &message) {
        m_status->setText(message);
        qWarning() << "拍照预览错误:" << message;
    });

    m_status->setText("摄像头准备中...");
    m_previewThread->start();
}

void CaptureWidget::stopPreview()
{
    if (!m_previewThread) {
        return;
    }

    m_previewWorker->stop();
    m_previewThread->quit();
    m_previewThread->wait();
    m_previewThread->deleteLater();
    m_previewThread = nullptr;
    m_previewWorker = nullptr;
    qDebug() << "停止拍照预览线程";
}

void CaptureWidget::updatePreviewFrame(const QImage &image)
{
    if (image.isNull()) {
        return;
    }
    m_lastFrame = image;
    m_preview->setPixmap(QPixmap::fromImage(image)
                              .scaled(m_preview->size(), Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation));
    if (!m_status->text().isEmpty()) {
        m_status->setText("");
    }
}

QString CaptureWidget::resolvePhotoDir() const
{
    QString latestDeviceId;
    if (DatabaseManager::instance().loadLatestDeviceId(latestDeviceId)) {
        QString videoPath;
        QString photoPath;
        if (DatabaseManager::instance().loadSettingsPaths(latestDeviceId, videoPath, photoPath)) {
            if (!photoPath.trimmed().isEmpty()) {
                return photoPath;
            }
        }
    }
    return QDir::currentPath();
}
