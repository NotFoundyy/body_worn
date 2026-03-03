#ifndef MAINCONTROLLER_H
#define MAINCONTROLLER_H

#include <QWidget>

class MainWindow;
class SettingsWidget;
class TranscodeWidget;
class PlaybackWidget;
class CaptureWidget;
class PhotosWidget;
class LogWidget;

class MainController
{
public:
    explicit MainController(MainWindow *view);
    void handleStartupFinished();

private:
    void showSettings();
    void showLogin();
    void showTranscode();
    void showPlayback();
    void showCapture();
    void showPhotos();
    void showLogs();

    MainWindow *m_view;
    SettingsWidget *m_settings;
    QWidget *m_login;
    TranscodeWidget *m_transcode;
    PlaybackWidget *m_playback;
    CaptureWidget *m_capture;
    PhotosWidget *m_photos;
    LogWidget *m_logs;
};

#endif //主控制器
