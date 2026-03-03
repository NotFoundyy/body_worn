#ifndef FFMPEG_PLAYER_H
#define FFMPEG_PLAYER_H

#include <QObject>
#include <QMutex>
#include <QWaitCondition>
#include <QImage>

struct AVFormatContext;
struct AVCodecContext;
struct AVFrame;
struct AVPacket;
struct SwsContext;

class FfmpegPlayer : public QObject
{
    Q_OBJECT

public:
    explicit FfmpegPlayer(QObject *parent = nullptr);
    ~FfmpegPlayer();

    void setPlaybackRate(double rate);

public slots:
    void setFile(const QString &filePath);
    void start();
    void stop();
    void pause(bool paused);
    void seekTo(qint64 positionMs);

signals:
    void frameReady(const QImage &image);
    void durationChanged(qint64 durationMs);
    void positionChanged(qint64 positionMs);
    void playbackFinished();
    void errorOccurred(const QString &message);

private:
    bool openInput();
    void closeInput();
    void decodeLoop();
    int64_t framePtsMs(const AVFrame *frame) const;

    QString m_filePath;
    AVFormatContext *m_formatCtx;
    AVCodecContext *m_codecCtx;
    AVFrame *m_frame;
    AVPacket *m_packet;
    SwsContext *m_swsCtx;
    int m_videoIndex;
    int m_srcW;
    int m_srcH;
    int m_dstW;
    int m_dstH;
    int m_srcFmt;
    int m_dstFmt;
    uint8_t *m_rgbData[4];
    int m_rgbLinesize[4];

    QMutex m_mutex;
    QWaitCondition m_pauseCond;
    bool m_running;
    bool m_paused;
    bool m_stopReq;
    qint64 m_seekReqMs;
    double m_playbackRate;
    qint64 m_durationMs;
};

#endif //FFMPEG_PLAYER_H
