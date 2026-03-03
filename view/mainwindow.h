#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QWidget>

class QLabel;
class QPushButton;
class QThread;
class QTimer;
class CameraPreview;
class QtCameraPreview;
class QShowEvent;
class QCloseEvent;
class QResizeEvent;
class QProgressBar;
class QSplitter;

class MainWindow : public QWidget
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow();
    void setLoggedIn(bool loggedIn, const QString &account = QString());
    void pauseRecordingForPlayback();
    void resumeRecordingAfterPlayback();
    int loggedUserId() const;
    void refreshDeviceId();

signals:
    void loginRequested();
    void transcodeRequested();
    void playbackRequested();
    void captureRequested();
    void photosRequested();
    void settingsRequested();
    void logsRequested();

protected:
    void showEvent(QShowEvent *event) override;
    void closeEvent(QCloseEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private:
    void updateDashboard();
    void startPreview();
    void stopPreview();
    void startRecordingCycle();
    void stopRecordingCycle();
    QString resolveVideoOutputDir() const;
    QString resolvePhotoOutputDir() const;
    void updatePreviewFrame(const QImage &image);
    void captureSnapshot();

    QLabel *m_title;
    QLabel *m_subTitle;
    QLabel *m_preview;
    QLabel *m_deviceLabel;
    QLabel *m_statusLabel;
    QLabel *m_timeLabel;
    QLabel *m_dashTitle;
    QLabel *m_dashDevice;
    QLabel *m_dashCamera;
    QLabel *m_dashVideo;
    QLabel *m_dashPhoto;
    QLabel *m_storageText;
    QLabel *m_recordDot;
    QLabel *m_recordText;
    QProgressBar *m_storageBar;
    QLabel *m_todayTotal;
    QLabel *m_todayVideoDot;
    QLabel *m_todayPhotoDot;
    QWidget *m_leftPanel;
    QWidget *m_rightPanel;
    QSplitter *m_mainSplitter;
    QPushButton *m_transcode;
    QPushButton *m_playback;
    QPushButton *m_capture;
    QPushButton *m_photos;
    QPushButton *m_settings;
    QPushButton *m_logs;
    QPushButton *m_exit;
    bool m_loggedIn;
    CameraPreview *m_previewWorker;
    QThread *m_previewThread;
    QtCameraPreview *m_qtPreview;
    bool m_useQtPreview;
    QString m_cameraDevice;
    QString m_loggedAccount;
    int m_loggedUserId;
    bool m_previewRotate180;
    QImage m_lastPreviewFrame;
};

#endif //主界面
