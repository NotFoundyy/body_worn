#ifndef CAMERA_PREVIEW_H
#define CAMERA_PREVIEW_H

#include <QObject>
#include <QImage>
#include <QElapsedTimer>
#include <QMutex>

struct AVFrame;
struct AVFormatContext;
struct AVCodecContext;
struct AVStream;
struct SwsContext;
struct AVPacket;

class CameraPreview : public QObject
{
    Q_OBJECT

public:
    explicit CameraPreview(QObject *parent = nullptr);
    void setDeviceName(const QString &deviceName);

public slots:
    void start();
    void stop();
    void enableRecording(const QString &outputDir, int segmentSeconds, bool rotate180);
    void disableRecording();

signals:
    void frameReady(const QImage &image);
    void errorOccurred(const QString &message);
    void recordFileStarted(const QString &filePath);
    void recordFileSaved(const QString &filePath);
    void recordError(const QString &message);

private:
    void openRecorder(int width, int height, int srcFmt, const QString &outputDir, bool rotate180, int segmentSeconds);
    void closeRecorder();
    void rotate180Yuv420p(const AVFrame *src, AVFrame *dst);

    QString m_deviceName;
    bool m_running;

    QMutex m_recordMutex;
    bool m_recording;
    QString m_requestedOutputDir;
    int m_requestedSegmentSeconds;
    bool m_requestedRotate180;
    int m_segmentSeconds;
    QString m_outputDir;
    bool m_recordRotate180;
    QElapsedTimer m_segmentTimer;

    AVFormatContext *m_outFmtCtx;
    AVCodecContext *m_encCtx;
    AVStream *m_outStream;
    SwsContext *m_swsRecordCtx;
    AVFrame *m_recordFrame;
    AVFrame *m_flipFrame;
    AVPacket *m_recordPkt;
    int64_t m_recordPts;
    int m_recordW;
    int m_recordH;
    int m_recordSrcFmt;
    QString m_currentFile;
};

#endif //摄像头预览
