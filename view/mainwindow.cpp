#pragma execution_character_set("utf-8")

#include "mainwindow.h"

#include "model/camera_preview.h"
#include "model/database_manager.h"
#include "model/ffmpeg_manager.h"
#include "model/qt_camera_preview.h"

#include <QCameraInfo>
#include <QCoreApplication>
#include <QDate>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QMessageBox>
#include <QCloseEvent>
#include <QPixmap>
#include <QProgressBar>
#include <QPushButton>
#include <QResizeEvent>
#include <QShowEvent>
#include <QSize>
#include <QSizePolicy>
#include <QSplitter>
#include <QThread>
#include <QTimer>
#include <QTransform>
#include <QVBoxLayout>
#include <QStorageInfo>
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

MainWindow::MainWindow(QWidget *parent)
    : QWidget(parent)
    , m_title(new QLabel(this))
    , m_subTitle(new QLabel(this))
    , m_preview(new QLabel(this))
    , m_deviceLabel(new QLabel(this))
    , m_statusLabel(new QLabel(this))
    , m_timeLabel(new QLabel(this))
    , m_dashTitle(new QLabel(this))
        , m_dashDevice(new QLabel(this))
    , m_dashCamera(new QLabel(this))
    , m_dashVideo(new QLabel(this))
    , m_dashPhoto(new QLabel(this))
    , m_storageText(new QLabel(this))
    , m_recordDot(new QLabel(this))
    , m_recordText(new QLabel(this))
    , m_storageBar(new QProgressBar(this))
    , m_todayTotal(new QLabel(this))
    , m_todayVideoDot(new QLabel(this))
    , m_todayPhotoDot(new QLabel(this))
    , m_leftPanel(new QWidget(this))
    , m_rightPanel(new QWidget(this))
    , m_mainSplitter(new QSplitter(Qt::Horizontal, this))
        , m_transcode(new QPushButton("录像转码", this))
    , m_playback(new QPushButton("录像回放", this))
    , m_capture(new QPushButton("现场拍照", this))
    , m_photos(new QPushButton("现场图片", this))
    , m_settings(new QPushButton("系统设置", this))
    , m_logs(new QPushButton("操作日志", this))
    , m_exit(new QPushButton("登录", this))
    , m_loggedIn(false)
    , m_previewWorker(nullptr)
    , m_previewThread(nullptr)
    , m_qtPreview(nullptr)
    , m_useQtPreview(false)
    , m_loggedUserId(-1)
    , m_previewRotate180(false)
{
    setWindowTitle("执法记录仪");
    resize(1024, 620);

    m_title->setText("执法记录仪");
    QFont titleFont = m_title->font();
    titleFont.setPointSize(20);
    titleFont.setBold(true);
    m_title->setFont(titleFont);

    m_subTitle->setText("主界面");
    QFont subFont = m_subTitle->font();
    subFont.setPointSize(12);
    m_subTitle->setFont(subFont);

    m_statusLabel->setText("状态：未登录");
    m_timeLabel->setText(QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss"));

    auto *timer = new QTimer(this);
    timer->setInterval(1000);
    connect(timer, &QTimer::timeout, this, [this]() {
        m_timeLabel->setText(QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss"));
        static int tick = 0;
        if (++tick % 3 == 0) {
            updateDashboard();
        }
    });
    timer->start();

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
    const QString headerIconPath = resolveIcon("logo.png");
    if (!headerIconPath.isEmpty()) {
        headerIcon->setPixmap(QPixmap(headerIconPath).scaled(22, 22, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    }
    header->addWidget(headerIcon);

    m_title->setObjectName("pageTitle");
    m_subTitle->setObjectName("pageSubtitle");
    auto *titleStack = new QVBoxLayout();
    titleStack->setSpacing(2);
    titleStack->addWidget(m_title);
    titleStack->addWidget(m_subTitle);
    header->addLayout(titleStack);
    header->addStretch(1);

    m_statusLabel->setProperty("pill", true);
    m_timeLabel->setProperty("pill", true);
    header->addWidget(m_statusLabel);
    header->addSpacing(8);
    header->addWidget(m_timeLabel);

    m_preview->setText("实时预览区域");
    m_preview->setAlignment(Qt::AlignCenter);
    m_preview->setMinimumSize(680, 380);
    m_preview->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    m_deviceLabel->setText("设备编号：--");
    m_deviceLabel->setObjectName("deviceLabel");
    m_deviceLabel->setVisible(false);

    auto *left = new QVBoxLayout();
    left->addWidget(m_preview, 1);
    left->setContentsMargins(0, 0, 0, 0);
    m_leftPanel->setLayout(left);

    auto *right = new QVBoxLayout(m_rightPanel);
    right->setContentsMargins(18, 18, 18, 18);
    right->setSpacing(16);

    //上半区：系统概览
    auto *dashboard = new QWidget(m_rightPanel);
    dashboard->setObjectName("dashboardPanel");
    auto *dashLayout = new QVBoxLayout(dashboard);
    dashLayout->setContentsMargins(14, 14, 14, 14);
    dashLayout->setSpacing(10);

    m_dashTitle->setText("系统概览");
    m_dashTitle->setObjectName("dashTitle");

    auto *dashRow1 = new QHBoxLayout();
    dashRow1->addWidget(new QLabel("录制状态：", dashboard));
    m_recordDot->setFixedSize(10, 10);
    dashRow1->addWidget(m_recordDot);
    dashRow1->addSpacing(6);
    dashRow1->addWidget(m_recordText, 1);

    auto *dashRow2 = new QHBoxLayout();
    dashRow2->addWidget(new QLabel("设备编号：", dashboard));
    dashRow2->addWidget(m_dashDevice, 1);

    auto *dashRow3 = new QHBoxLayout();
    dashRow3->addWidget(new QLabel("摄 像 头：", dashboard));
    dashRow3->addWidget(m_dashCamera, 1);

    auto *dashRow4 = new QHBoxLayout();
    dashRow4->addWidget(new QLabel("存储空间：", dashboard));
    dashRow4->addWidget(m_storageBar, 1);
    dashRow4->addSpacing(10);
    dashRow4->addWidget(m_storageText, 1);

    auto *dashRow5 = new QHBoxLayout();
    dashRow5->addWidget(new QLabel("今日产出：", dashboard));

    auto *todayPanel = new QWidget(dashboard);
    todayPanel->setObjectName("todayPanel");
    auto *todayLayout = new QHBoxLayout(todayPanel);
    todayLayout->setContentsMargins(12, 8, 12, 8);
    todayLayout->setSpacing(16);

    auto *totalBlock = new QWidget(todayPanel);
    auto *totalLayout = new QVBoxLayout(totalBlock);
    totalLayout->setContentsMargins(0, 0, 0, 0);
    totalLayout->setSpacing(2);
    auto *totalTitle = new QLabel("今日总量", totalBlock);
    totalTitle->setObjectName("todayTitle");
    totalLayout->addWidget(totalTitle);
    totalLayout->addWidget(m_todayTotal);

    auto *detailBlock = new QWidget(todayPanel);
    auto *detailLayout = new QVBoxLayout(detailBlock);
    detailLayout->setContentsMargins(0, 0, 0, 0);
    detailLayout->setSpacing(6);

    auto *videoRow = new QHBoxLayout();
    videoRow->addWidget(m_todayVideoDot);
    videoRow->addSpacing(6);
    videoRow->addWidget(new QLabel("录像", todayPanel));
    videoRow->addSpacing(6);
    videoRow->addWidget(m_dashVideo);
    videoRow->addStretch(1);
    detailLayout->addLayout(videoRow);

    auto *photoRow = new QHBoxLayout();
    photoRow->addWidget(m_todayPhotoDot);
    photoRow->addSpacing(6);
    photoRow->addWidget(new QLabel("图片", todayPanel));
    photoRow->addSpacing(6);
    photoRow->addWidget(m_dashPhoto);
    photoRow->addStretch(1);
    detailLayout->addLayout(photoRow);

    todayLayout->addWidget(totalBlock, 1);
    todayLayout->addWidget(detailBlock, 2);
    dashRow5->addWidget(todayPanel, 1);

    dashLayout->addWidget(m_dashTitle);
    dashLayout->addLayout(dashRow1);
    dashLayout->addLayout(dashRow2);
    dashLayout->addLayout(dashRow3);
    dashLayout->addLayout(dashRow4);
    dashLayout->addLayout(dashRow5);
    dashLayout->addStretch(1);

    //下半区：功能按钮
    auto *actionPanel = new QWidget(m_rightPanel);
    actionPanel->setObjectName("actionPanel");
    auto *actionLayout = new QVBoxLayout(actionPanel);
    actionLayout->setContentsMargins(0, 0, 0, 0);
    actionLayout->setSpacing(16);

    auto *grid = new QGridLayout();
    grid->setHorizontalSpacing(16);
    grid->setVerticalSpacing(14);
    grid->addWidget(m_transcode, 0, 0);
    grid->addWidget(m_playback, 0, 1);
    grid->addWidget(m_capture, 1, 0);
    grid->addWidget(m_photos, 1, 1);
    grid->addWidget(m_settings, 2, 0);
    grid->addWidget(m_logs, 2, 1);
    actionLayout->addLayout(grid);
    actionLayout->addStretch(1);
    actionLayout->addWidget(m_exit);

    right->addWidget(dashboard, 2);
    right->addWidget(actionPanel, 1);

    m_mainSplitter->setChildrenCollapsible(false);
    m_mainSplitter->addWidget(m_leftPanel);
    m_mainSplitter->addWidget(m_rightPanel);
    m_mainSplitter->setStretchFactor(0, 7);
    m_mainSplitter->setStretchFactor(1, 3);
    m_mainSplitter->setHandleWidth(2);
    const int totalWidth = width() - 36;
    m_mainSplitter->setSizes({static_cast<int>(totalWidth * 0.7), static_cast<int>(totalWidth * 0.3)});

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(18, 16, 18, 16);
    layout->setSpacing(14);
    layout->addWidget(headerBar);
    layout->addWidget(m_mainSplitter, 1);

    const int btnHeight = 52;
    const int btnWidth = 150;
    m_transcode->setFixedHeight(btnHeight);
    m_playback->setFixedHeight(btnHeight);
    m_capture->setFixedHeight(btnHeight);
    m_photos->setFixedHeight(btnHeight);
    m_settings->setFixedHeight(btnHeight);
    m_logs->setFixedHeight(btnHeight);
    m_transcode->setMinimumWidth(btnWidth);
    m_playback->setMinimumWidth(btnWidth);
    m_capture->setMinimumWidth(btnWidth);
    m_photos->setMinimumWidth(btnWidth);
    m_settings->setMinimumWidth(btnWidth);
    m_logs->setMinimumWidth(btnWidth);
    m_exit->setFixedHeight(48);

    m_exit->setObjectName("loginButton");
    m_preview->setObjectName("preview");
    m_statusLabel->setObjectName("statusLabel");
    m_timeLabel->setObjectName("timeLabel");
    m_rightPanel->setObjectName("rightPanel");
    m_storageBar->setRange(0, 100);
    m_storageBar->setTextVisible(false);
    m_todayTotal->setObjectName("todayTotal");
    m_dashVideo->setObjectName("todayValue");
    m_dashPhoto->setObjectName("todayValue");
    m_todayVideoDot->setObjectName("todayVideoDot");
    m_todayPhotoDot->setObjectName("todayPhotoDot");
    m_todayVideoDot->setFixedSize(8, 8);
    m_todayPhotoDot->setFixedSize(8, 8);

    refreshDeviceId();
    updateDashboard();
    QTimer::singleShot(0, this, [this]() {
        if (!m_mainSplitter) {
            return;
        }
        const int totalWidth = m_mainSplitter->width();
        const int leftWidth = static_cast<int>(totalWidth * 0.7);
        m_mainSplitter->setSizes({leftWidth, totalWidth - leftWidth});
    });

    const auto applyIcon = [&](QPushButton *button, const QString &fileName) {
        const QString path = resolveIcon(fileName);
        if (!path.isEmpty()) {
            button->setIcon(QIcon(path));
            button->setIconSize(QSize(22, 22));
        }
    };

    applyIcon(m_transcode, "录像.png");
    applyIcon(m_playback, "回放.png");
    applyIcon(m_capture, "拍照.png");
    applyIcon(m_photos, "图片.png");
    applyIcon(m_settings, "setting.png");
    applyIcon(m_logs, "日志.png");

    //未登录时阻止进入业务功能
    auto requireLogin = [this]() -> bool {
        if (!m_loggedIn) {
            QMessageBox::information(this, "提示", "请先登录");
            return true;
        }
        return false;
    };

    connect(m_transcode, &QPushButton::clicked, this, [this, requireLogin]() {
        if (requireLogin()) return;
        emit transcodeRequested();
    });
    connect(m_playback, &QPushButton::clicked, this, [this, requireLogin]() {
        if (requireLogin()) return;
        emit playbackRequested();
    });
    connect(m_capture, &QPushButton::clicked, this, [this, requireLogin]() {
        if (requireLogin()) return;
        captureSnapshot();
    });
    connect(m_photos, &QPushButton::clicked, this, [this, requireLogin]() {
        if (requireLogin()) return;
        emit photosRequested();
    });
    connect(m_settings, &QPushButton::clicked, this, [this, requireLogin]() {
        if (requireLogin()) return;
        emit settingsRequested();
    });
    connect(m_logs, &QPushButton::clicked, this, [this, requireLogin]() {
        if (requireLogin()) return;
        emit logsRequested();
    });

    connect(m_exit, &QPushButton::clicked, this, [this]() {
        if (m_loggedIn) {
            const auto ret = QMessageBox::question(this, "提示", "确认退出登录？",
                                                   QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
            if (ret == QMessageBox::Yes) {
                qDebug() << "用户退出登录";
                setLoggedIn(false);
            }
        } else {
            qDebug() << "请求进入登录界面";
            emit loginRequested();
        }
    });

    //未登录时仅做预览，登录后额外录制
    startPreview();

}

MainWindow::~MainWindow()
{
    stopRecordingCycle();
    stopPreview();
}

void MainWindow::setLoggedIn(bool loggedIn, const QString &account)
{
    m_loggedIn = loggedIn;
    if (m_loggedIn) {
        //登录后启动录制周期
        m_statusLabel->setText(QString("状态：已登录（%1）").arg(account));
        m_exit->setText("退出");
        qDebug() << "登录成功，开始录制周期:" << account;
        m_loggedAccount = account;
        m_loggedUserId = DatabaseManager::instance().userIdByAccount(account);
        if (m_loggedUserId <= 0) {
            qWarning() << "未找到用户ID，无法写入录制记录:" << account;
        } else {
            DatabaseManager::instance().addOperationLog(m_loggedUserId, "登录", QString("账号：%1").arg(account));
        }
        startRecordingCycle();
    } else {
        //退出登录后停止录制
        m_statusLabel->setText("状态：未登录");
        m_exit->setText("登录");
        qDebug() << "退出登录，停止录制周期";
        if (m_loggedUserId > 0) {
            DatabaseManager::instance().addOperationLog(m_loggedUserId, "退出登录", QString("账号：%1").arg(m_loggedAccount));
        }
        stopRecordingCycle();
        startPreview();
        m_loggedAccount.clear();
        m_loggedUserId = -1;
    }
    updateDashboard();
}

void MainWindow::pauseRecordingForPlayback()
{
    if (!m_loggedIn) {
        return;
    }
    qDebug() << "进入回放界面，暂停录制";
    DatabaseManager::instance().addOperationLog(m_loggedUserId, "暂停录制", "进入回放界面");
    stopRecordingCycle();
}

void MainWindow::resumeRecordingAfterPlayback()
{
    if (!m_loggedIn) {
        return;
    }
    qDebug() << "退出回放界面，恢复录制";
    DatabaseManager::instance().addOperationLog(m_loggedUserId, "恢复录制", "退出回放界面");
    startRecordingCycle();
}

int MainWindow::loggedUserId() const
{
    return m_loggedUserId;
}

void MainWindow::refreshDeviceId()
{
    QString latestDeviceId;
    if (DatabaseManager::instance().loadLatestDeviceId(latestDeviceId)) {
        m_deviceLabel->setText(QString("设备编号：%1").arg(latestDeviceId));
        qDebug() << "刷新设备编号:" << latestDeviceId;
    } else {
        m_deviceLabel->setText("设备编号：--");
        qDebug() << "未找到最近设备编号，使用默认展示";
    }
}

void MainWindow::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    //每次回到主界面刷新设备编号
    refreshDeviceId();
    updateDashboard();
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    const auto ret = QMessageBox::question(this, "提示", "确认退出程序？",
                                           QMessageBox::Yes | QMessageBox::No,
                                           QMessageBox::No);
    if (ret == QMessageBox::Yes) {
        if (m_loggedUserId > 0) {
            DatabaseManager::instance().addOperationLog(m_loggedUserId, "退出程序", "");
        }
        event->accept();
    } else {
        event->ignore();
    }
}

void MainWindow::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    if (!m_mainSplitter) {
        return;
    }
    const int totalWidth = m_mainSplitter->width();
    const int leftWidth = static_cast<int>(totalWidth * 0.7);
    m_mainSplitter->setSizes({leftWidth, totalWidth - leftWidth});
}

void MainWindow::updateDashboard()
{
    const bool recording = m_loggedIn;
    m_recordText->setText(recording ? "录制中" : "未录制");
    m_recordDot->setStyleSheet(recording
        ? "background:#22c55e;border-radius:5px;"
        : "background:#94a3b8;border-radius:5px;");

    m_dashDevice->setText(m_deviceLabel->text().replace("设备编号：", ""));
    const QString cameraName = FfmpegManager::instance().preferredCameraName();
    m_dashCamera->setText(cameraName.isEmpty() ? "自动" : cameraName);

    const QString today = QDate::currentDate().toString("yyyy-MM-dd");
    QList<DatabaseManager::SourceRecord> todayVideos;
    int videoCount = 0;
    if (DatabaseManager::instance().loadVideoSourcesByDate(today, todayVideos)) {
        for (const auto &record : todayVideos) {
            if (record.state == 1) {
                ++videoCount;
            }
        }
    }
    m_dashVideo->setText(QString::number(videoCount));

    QList<DatabaseManager::SourceRecord> todayPhotos;
    int photoCount = 0;
    if (DatabaseManager::instance().loadPhotoSourcesByDate(today, todayPhotos)) {
        photoCount = todayPhotos.size();
    }
    m_dashPhoto->setText(QString::number(photoCount));
    m_todayTotal->setText(QString::number(videoCount + photoCount));

    const QString basePath = resolveVideoOutputDir();
    QStorageInfo storage(basePath);
    if (storage.isValid() && storage.isReady() && storage.bytesTotal() > 0) {
        const double totalGb = storage.bytesTotal() / (1024.0 * 1024.0 * 1024.0);
        const double freeGb = storage.bytesAvailable() / (1024.0 * 1024.0 * 1024.0);
        const double usedGb = totalGb - freeGb;
        const int percent = static_cast<int>((usedGb / totalGb) * 100.0);
        const int safePercent = qBound(0, percent, 100);

        QString chunkColor("#2f6fed");
        if (safePercent >= 90) {
            chunkColor = "#ef4444";
        } else if (safePercent >= 75) {
            chunkColor = "#f59e0b";
        }

        m_storageBar->setValue(safePercent);
        m_storageBar->setStyleSheet(QString("QProgressBar::chunk{background:%1;border-radius:8px;}").arg(chunkColor));
        m_storageText->setText(QString("已用 %1G / %2G (%3%)")
            .arg(usedGb, 0, 'f', 1)
            .arg(totalGb, 0, 'f', 1)
            .arg(safePercent));
        if (safePercent >= 90) {
            m_storageText->setStyleSheet("color:#ef4444;");
        } else if (safePercent >= 75) {
            m_storageText->setStyleSheet("color:#f59e0b;");
        } else {
            m_storageText->setStyleSheet("");
        }
    } else {
        m_storageBar->setValue(0);
        m_storageBar->setStyleSheet("QProgressBar::chunk{background:#94a3b8;border-radius:8px;}");
        m_storageText->setText("--");
        m_storageText->setStyleSheet("");
    }
}


void MainWindow::startPreview()
{
    if (!ensureCameraAvailable(this)) {
        m_preview->setText("未检测到摄像头");
        return;
    }

    m_cameraDevice = FfmpegManager::instance().preferredCameraName();
    if (m_useQtPreview) {
        if (!m_qtPreview) {
            m_qtPreview = new QtCameraPreview(this);
            m_qtPreview->setDeviceName(m_cameraDevice);
            connect(m_qtPreview, &QtCameraPreview::frameReady, this, [this](const QImage &image) {
                updatePreviewFrame(image);
            });
            connect(m_qtPreview, &QtCameraPreview::errorOccurred, this, [this](const QString &message) {
                m_preview->setText(message);
            });
        }
        //Qt预览默认不旋转
        m_previewRotate180 = false;
        qDebug() << "启动 Qt 摄像头预览";
        m_qtPreview->start();
        return;
    }

    if (m_previewThread) {
        return;
    }

    m_previewWorker = new CameraPreview();
    m_previewWorker->setDeviceName(m_cameraDevice);
    m_previewThread = new QThread(this);
    m_previewWorker->moveToThread(m_previewThread);

    connect(m_previewThread, &QThread::started, m_previewWorker, &CameraPreview::start);
    connect(m_previewThread, &QThread::finished, m_previewWorker, &QObject::deleteLater);
    connect(this, &MainWindow::destroyed, m_previewWorker, &CameraPreview::stop);
    connect(this, &MainWindow::destroyed, m_previewThread, &QThread::quit);

    connect(m_previewWorker, &CameraPreview::frameReady, this, [this](const QImage &image) {
        updatePreviewFrame(image);
    });
    connect(m_previewWorker, &CameraPreview::errorOccurred, this, [this](const QString &message) {
        m_preview->setText(message);
        qWarning() << "预览错误:" << message;
    });
    connect(m_previewWorker, &CameraPreview::recordFileStarted, this, [this](const QString &filePath) {
        if (m_loggedUserId > 0) {
            const QString date = QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss");
            if (DatabaseManager::instance().addSourceRecord(m_loggedUserId, date, "video", filePath)) {
                qDebug() << "录制记录写入数据库:" << filePath;
            }
            DatabaseManager::instance().addOperationLog(m_loggedUserId, "开始录制", filePath);
        }
    });
    connect(m_previewWorker, &CameraPreview::recordFileSaved, this, [this](const QString &filePath) {
        if (DatabaseManager::instance().markSourceRecordReady(filePath)) {
            qDebug() << "录制记录更新为可回放:" << filePath;
        } else {
            qWarning() << "录制记录状态更新失败:" << filePath;
        }
        qDebug() << "录制完成:" << filePath;
        if (m_loggedUserId > 0) {
            DatabaseManager::instance().addOperationLog(m_loggedUserId, "录制完成", filePath);
        }
    });
    connect(m_previewWorker, &CameraPreview::recordError, this, [this](const QString &message) {
        qWarning() << "录制错误:" << message;
        if (m_loggedUserId > 0) {
            DatabaseManager::instance().addOperationLog(m_loggedUserId, "录制错误", message);
        }
    });

    //FFmpeg预览默认不旋转，如有需要可再打开
    m_previewRotate180 = false;
    qDebug() << "启动 FFmpeg 摄像头预览";
    m_previewThread->start();
}

void MainWindow::stopPreview()
{
    if (m_qtPreview) {
        m_qtPreview->stop();
        qDebug() << "停止 Qt 摄像头预览";
    }

    if (!m_previewThread) {
        return;
    }
    m_previewWorker->stop();
    m_previewThread->quit();
    m_previewThread->wait();
    m_previewThread->deleteLater();
    m_previewThread = nullptr;
    m_previewWorker = nullptr;
    qDebug() << "停止 FFmpeg 摄像头预览";
}

void MainWindow::startRecordingCycle()
{
    if (!m_previewWorker) {
        startPreview();
    }
    if (!m_previewWorker) {
        qWarning() << "录制启动失败：预览线程未就绪";
        return;
    }

    const QString outputDir = resolveVideoOutputDir();
    if (outputDir.isEmpty()) {
        qWarning() << "录制路径为空，无法启动录制";
        return;
    }

    //录制参数由采集线程读取，这里只更新请求状态
    m_previewWorker->enableRecording(outputDir, 30, false);
    qDebug() << "启动录制线程，输出目录:" << outputDir;
    if (m_loggedUserId > 0) {
        DatabaseManager::instance().addOperationLog(m_loggedUserId, "启动录制周期", outputDir);
    }
}

void MainWindow::stopRecordingCycle()
{
    if (m_previewWorker) {
        m_previewWorker->disableRecording();
    }
    qDebug() << "录制周期已停止";
    if (m_loggedUserId > 0) {
        DatabaseManager::instance().addOperationLog(m_loggedUserId, "停止录制周期", "");
    }
}

QString MainWindow::resolveVideoOutputDir() const
{
    QString latestDeviceId;
    if (!DatabaseManager::instance().loadLatestDeviceId(latestDeviceId)) {
        return QCoreApplication::applicationDirPath();
    }

    QString videoPath;
    QString photoPath;
    if (DatabaseManager::instance().loadSettingsPaths(latestDeviceId, videoPath, photoPath)) {
        return videoPath.isEmpty() ? QCoreApplication::applicationDirPath() : videoPath;
    }
    return QCoreApplication::applicationDirPath();
}

QString MainWindow::resolvePhotoOutputDir() const
{
    QString latestDeviceId;
    if (!DatabaseManager::instance().loadLatestDeviceId(latestDeviceId)) {
        return QCoreApplication::applicationDirPath();
    }

    QString videoPath;
    QString photoPath;
    if (DatabaseManager::instance().loadSettingsPaths(latestDeviceId, videoPath, photoPath)) {
        return photoPath.isEmpty() ? QCoreApplication::applicationDirPath() : photoPath;
    }
    return QCoreApplication::applicationDirPath();
}

void MainWindow::updatePreviewFrame(const QImage &image)
{
    if (image.isNull()) {
        return;
    }
    m_lastPreviewFrame = image;
    //修正倒置预览，并尽量铺满显示区域
    QPixmap pixmap = QPixmap::fromImage(image);
    if (m_previewRotate180) {
        pixmap = pixmap.transformed(QTransform().rotate(180));
    }
    m_preview->setPixmap(pixmap.scaled(m_preview->size(),
                                       Qt::KeepAspectRatioByExpanding,
                                       Qt::SmoothTransformation));
}

void MainWindow::captureSnapshot()
{
    if (m_lastPreviewFrame.isNull()) {
        QMessageBox::warning(this, "提示", "当前没有可用画面");
        return;
    }

    const QString dirPath = resolvePhotoOutputDir();
    QDir dir(dirPath);
    if (!dir.exists()) {
        dir.mkpath(".");
    }

    const QString name = QString("capture_%1.png").arg(QDateTime::currentDateTime().toString("yyyyMMddhhmmss"));
    const QString filePath = dir.filePath(name);
    if (!m_lastPreviewFrame.save(filePath)) {
        QMessageBox::warning(this, "提示", "保存截图失败");
        if (m_loggedUserId > 0) {
            DatabaseManager::instance().addOperationLog(m_loggedUserId, "截图失败", filePath);
        }
        return;
    }

    const QString date = QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss");
    if (!DatabaseManager::instance().addSourceRecord(m_loggedUserId, date, "photo", filePath)) {
        QMessageBox::warning(this, "提示", "截图已保存，但写入数据库失败");
        if (m_loggedUserId > 0) {
            DatabaseManager::instance().addOperationLog(m_loggedUserId, "截图写入失败", filePath);
        }
        return;
    }

    QMessageBox::information(this, "提示", QString("截图成功：%1").arg(filePath));
    if (m_loggedUserId > 0) {
        DatabaseManager::instance().addOperationLog(m_loggedUserId, "现场拍照", filePath);
    }
    qDebug() << "主界面截图成功:" << filePath;
}
