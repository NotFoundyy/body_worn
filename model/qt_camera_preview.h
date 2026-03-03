#ifndef QT_CAMERA_PREVIEW_H
#define QT_CAMERA_PREVIEW_H

#include <QObject>
#include <QImage>

class QCamera;
class QVideoProbe;
class QVideoFrame;

class QtCameraPreview : public QObject
{
    Q_OBJECT

public:
    explicit QtCameraPreview(QObject *parent = nullptr);
    void setDeviceName(const QString &deviceName);

public slots:
    void start();
    void stop();

signals:
    void frameReady(const QImage &image);
    void errorOccurred(const QString &message);

private:
    void handleVideoFrame(const QVideoFrame &frame);

    QString m_deviceName;
    QCamera *m_camera;
    QVideoProbe *m_probe;
    bool m_running;
};

#endif //Qt摄像头预览
