#ifndef CAPTUREWIDGET_H
#define CAPTUREWIDGET_H

#include <QWidget>
#include <QImage>

class QLabel;
class QPushButton;
class QThread;
class CameraPreview;

class CaptureWidget : public QWidget
{
    Q_OBJECT

public:
    explicit CaptureWidget(QWidget *parent = nullptr);
    ~CaptureWidget();

signals:
    void backClicked();

private:
    void startPreview();
    void stopPreview();
    void updatePreviewFrame(const QImage &image);
    QString resolvePhotoDir() const;

    QLabel *m_title;
    QLabel *m_preview;
    QLabel *m_status;
    QPushButton *m_back;
    QPushButton *m_capture;

    QImage m_lastFrame;
    CameraPreview *m_previewWorker;
    QThread *m_previewThread;
};

#endif //现场拍照
