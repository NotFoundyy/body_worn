#pragma execution_character_set("utf-8")

#include "qt_camera_preview.h"

#include <QCamera>
#include <QCameraInfo>
#include <QVideoProbe>
#include <QVideoFrame>
#include <QAbstractVideoBuffer>
#include <QDebug>

QtCameraPreview::QtCameraPreview(QObject *parent)
    : QObject(parent)
    , m_camera(nullptr)
    , m_probe(nullptr)
    , m_running(false)
{
}

void QtCameraPreview::setDeviceName(const QString &deviceName)
{
    m_deviceName = deviceName;
}

void QtCameraPreview::start()
{
    //Qt预览，避免dshow直连崩溃
    if (m_running) {
        return;
    }
    m_running = true;

    QCameraInfo selected;
    const auto cameras = QCameraInfo::availableCameras();
    //根据名称匹配摄像头设备
    for (const QCameraInfo &info : cameras) {
        if (info.description().contains(m_deviceName, Qt::CaseInsensitive) ||
            info.deviceName().contains(m_deviceName, Qt::CaseInsensitive)) {
            selected = info;
            break;
        }
    }

    m_camera = selected.isNull() ? new QCamera(QCameraInfo::defaultCamera(), this)
                                 : new QCamera(selected, this);
    m_probe = new QVideoProbe(this);
    if (!m_probe->setSource(m_camera)) {
        qWarning() << "摄像头探针初始化失败";
        emit errorOccurred("摄像头探针初始化失败");
        m_running = false;
        return;
    }

    connect(m_probe, &QVideoProbe::videoFrameProbed, this, &QtCameraPreview::handleVideoFrame);
    m_camera->start();
    qDebug() << "Qt 摄像头预览启动";
}

void QtCameraPreview::stop()
{
    m_running = false;
    if (m_camera) {
        m_camera->stop();
        qDebug() << "Qt 摄像头预览停止";
    }
}

void QtCameraPreview::handleVideoFrame(const QVideoFrame &frame)
{
    if (!m_running) {
        return;
    }

    QVideoFrame clone(frame);
    if (!clone.map(QAbstractVideoBuffer::ReadOnly)) {
        qWarning() << "摄像头帧映射失败";
        return;
    }

    const QImage::Format format = QVideoFrame::imageFormatFromPixelFormat(clone.pixelFormat());
    QImage image;
    if (format != QImage::Format_Invalid) {
        image = QImage(clone.bits(), clone.width(), clone.height(), clone.bytesPerLine(), format).copy();
    }
    clone.unmap();

    if (!image.isNull()) {
        emit frameReady(image);
    }
}
