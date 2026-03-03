#include "maincontroller.h"

#include "model/database_manager.h"
#include "model/ffmpeg_manager.h"
#include "view/mainwindow.h"
#include "view/settingswidget.h"
#include "view/loginwidget.h"
#include "view/transcodewidget.h"
#include "view/playbackwidget.h"
#include "view/capturewidget.h"
#include "view/photoswidget.h"
#include "view/logwidget.h"

#include <QFileDialog>
#include <QMessageBox>
#include <QDebug>

MainController::MainController(MainWindow *view)
    : m_view(view)
    , m_settings(nullptr)
    , m_login(nullptr)
    , m_transcode(nullptr)
    , m_playback(nullptr)
    , m_capture(nullptr)
    , m_photos(nullptr)
    , m_logs(nullptr)
{
    QObject::connect(m_view, &MainWindow::loginRequested, [this]() { showLogin(); });
    QObject::connect(m_view, &MainWindow::transcodeRequested, [this]() { showTranscode(); });
    QObject::connect(m_view, &MainWindow::playbackRequested, [this]() { showPlayback(); });
    QObject::connect(m_view, &MainWindow::captureRequested, [this]() { showCapture(); });
    QObject::connect(m_view, &MainWindow::photosRequested, [this]() { showPhotos(); });
    QObject::connect(m_view, &MainWindow::settingsRequested, [this]() { showSettings(); });
    QObject::connect(m_view, &MainWindow::logsRequested, [this]() { showLogs(); });
}

void MainController::handleStartupFinished()
{
    qDebug() << "开机动画结束，进入设置界面";
    showSettings();
}

void MainController::showSettings()
{
    qDebug() << "打开设置界面";
    m_view->hide();
    if (!m_settings) {
        //延迟创建，降低启动时内存占用
        m_settings = new SettingsWidget();
        m_settings->setWindowModality(Qt::ApplicationModal);

        QObject::connect(m_settings, &SettingsWidget::browseVideoClicked, m_settings, [this]() {
            const QString dir = QFileDialog::getExistingDirectory(m_settings, "选择录像存储路径");
            if (!dir.isEmpty()) {
                m_settings->setVideoPath(dir);
                m_settings->setStatusText("内存检测中...");
                m_settings->autoCheckStorage(dir);
                qDebug() << "选择录像路径:" << dir;
            }
        });

        QObject::connect(m_settings, &SettingsWidget::browsePhotoClicked, m_settings, [this]() {
            const QString dir = QFileDialog::getExistingDirectory(m_settings, "选择图片存储路径");
            if (!dir.isEmpty()) {
                m_settings->setPhotoPath(dir);
                m_settings->setStatusText("内存检测中...");
                m_settings->autoCheckStorage(dir);
                qDebug() << "选择图片路径:" << dir;
            }
        });

        QObject::connect(m_settings, &SettingsWidget::confirmClicked, m_settings, [this]() {
            const QString deviceId = m_settings->deviceId();
            const QString total = m_settings->storageTotal();
            const QString remain = m_settings->storageRemain();
            const QString videoPath = m_settings->videoPath();
            const QString photoPath = m_settings->photoPath();
            const QString cameraName = m_settings->selectedCameraName();

            if (deviceId.isEmpty()) {
                QMessageBox::warning(m_settings, "提示", "设备编号不能为空");
                return;
            }
            if (videoPath.isEmpty() || photoPath.isEmpty()) {
                QMessageBox::warning(m_settings, "提示", "请设置录像与图片存储路径");
                return;
            }
            if (!DatabaseManager::instance().saveSettings(deviceId, total, remain, videoPath, photoPath)) {
                QMessageBox::warning(m_settings, "提示", "保存设置失败");
                qWarning() << "保存设置失败:" << deviceId;
                return;
            }
            qDebug() << "保存设置成功:" << deviceId;
            DatabaseManager::instance().addOperationLog(-1, "保存设置",
                                                       QString("设备：%1，录像：%2，图片：%3")
                                                       .arg(deviceId, videoPath, photoPath));
            if (!cameraName.isEmpty()) {
                DatabaseManager::instance().savePreferredCameraName(cameraName);
                FfmpegManager::instance().setPreferredCameraName(cameraName);
                qDebug() << "保存摄像头选择:" << cameraName;
            }
            const auto ret = QMessageBox::question(m_settings, "提示", "设置已保存，是否进入主界面？",
                                                   QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
            if (ret == QMessageBox::Yes) {
                m_settings->close();
                m_view->show();
            }
        });

        QObject::connect(m_settings, &SettingsWidget::cancelClicked, m_settings, [this]() {
            m_settings->close();
            qDebug() << "设置取消，返回主界面";
            DatabaseManager::instance().addOperationLog(-1, "取消设置", "返回主界面");
            m_view->show();
        });
    }

    m_settings->show();
    DatabaseManager::instance().addOperationLog(-1, "进入设置界面", "");
}

void MainController::showLogin()
{
    qDebug() << "打开登录界面";
    m_view->hide();
    if (!m_login) {
        m_login = new LoginWidget();
        QObject::connect(static_cast<LoginWidget *>(m_login), &LoginWidget::loginClicked, m_login, [this](const QString &account) {
            m_view->setLoggedIn(true, account);
            m_login->close();
            m_view->show();
            qDebug() << "登录完成，返回主界面";
        });
        QObject::connect(static_cast<LoginWidget *>(m_login), &LoginWidget::cancelClicked, m_login, [this]() {
            m_login->close();
            m_view->show();
            qDebug() << "登录取消，返回主界面";
        });
    }
    m_login->show();
    DatabaseManager::instance().addOperationLog(-1, "进入登录界面", "");
}

void MainController::showTranscode()
{
    qDebug() << "打开录像转码界面";
    m_view->hide();
    if (!m_transcode) {
        m_transcode = new TranscodeWidget();
        QObject::connect(m_transcode, &TranscodeWidget::backClicked, m_transcode, [this]() {
            m_transcode->close();
            m_view->show();
        });
    }
    m_transcode->show();
    DatabaseManager::instance().addOperationLog(m_view->loggedUserId(), "进入录像转码", "");
}

void MainController::showPlayback()
{
    qDebug() << "打开录像回放界面";
    m_view->hide();
    m_view->pauseRecordingForPlayback();
    if (!m_playback) {
        m_playback = new PlaybackWidget();
        QObject::connect(m_playback, &PlaybackWidget::backClicked, m_playback, [this]() {
            m_playback->close();
            m_view->resumeRecordingAfterPlayback();
            m_view->show();
        });
    }
    m_playback->setCurrentUserId(m_view->loggedUserId());
    m_playback->show();
    DatabaseManager::instance().addOperationLog(m_view->loggedUserId(), "进入录像回放", "");
}

void MainController::showCapture()
{
    qDebug() << "打开现场拍照界面";
    m_view->hide();
    if (!m_capture) {
        m_capture = new CaptureWidget();
        QObject::connect(m_capture, &CaptureWidget::backClicked, m_capture, [this]() {
            m_capture->close();
            m_view->show();
        });
    }
    m_capture->show();
    DatabaseManager::instance().addOperationLog(m_view->loggedUserId(), "进入现场拍照", "");
}

void MainController::showPhotos()
{
    qDebug() << "打开现场图片界面";
    m_view->hide();
    if (!m_photos) {
        m_photos = new PhotosWidget();
        QObject::connect(m_photos, &PhotosWidget::backClicked, m_photos, [this]() {
            m_photos->close();
            m_view->show();
        });
    }
    m_photos->show();
    DatabaseManager::instance().addOperationLog(m_view->loggedUserId(), "进入现场图片", "");
}

void MainController::showLogs()
{
    qDebug() << "打开操作日志界面";
    m_view->hide();
    if (!m_logs) {
        m_logs = new LogWidget();
        QObject::connect(m_logs, &LogWidget::backClicked, m_logs, [this]() {
            m_logs->close();
            m_view->show();
        });
    }
    m_logs->show();
    DatabaseManager::instance().addOperationLog(m_view->loggedUserId(), "查看操作日志", "");
}
