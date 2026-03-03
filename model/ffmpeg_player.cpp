#include "ffmpeg_player.h"

#include <QDebug>
#include <QElapsedTimer>
#include <QThread>

extern "C"
{
    #include "libavcodec/avcodec.h"
    #include "libavformat/avformat.h"
    #include "libavutil/imgutils.h"
    #include "libavutil/pixdesc.h"
    #include "libswscale/swscale.h"
}

namespace {
QString ffmpegError(int err)
{
    char buf[256];
    av_strerror(err, buf, sizeof(buf));
    return QString::fromLocal8Bit(buf);
}
}

FfmpegPlayer::FfmpegPlayer(QObject *parent)
    : QObject(parent)
    , m_formatCtx(nullptr)
    , m_codecCtx(nullptr)
    , m_frame(nullptr)
    , m_packet(nullptr)
    , m_swsCtx(nullptr)
    , m_videoIndex(-1)
    , m_srcW(0)
    , m_srcH(0)
    , m_dstW(0)
    , m_dstH(0)
    , m_srcFmt(AV_PIX_FMT_NONE)
    , m_dstFmt(AV_PIX_FMT_RGB24)
    , m_running(false)
    , m_paused(false)
    , m_stopReq(false)
    , m_seekReqMs(-1)
    , m_playbackRate(1.0)
    , m_durationMs(0)
{
    m_rgbData[0] = nullptr;
    m_rgbData[1] = nullptr;
    m_rgbData[2] = nullptr;
    m_rgbData[3] = nullptr;
    m_rgbLinesize[0] = 0;
    m_rgbLinesize[1] = 0;
    m_rgbLinesize[2] = 0;
    m_rgbLinesize[3] = 0;
}

FfmpegPlayer::~FfmpegPlayer()
{
    stop();
    closeInput();
}

void FfmpegPlayer::setPlaybackRate(double rate)
{
    QMutexLocker locker(&m_mutex);
    if (rate <= 0.0) {
        rate = 1.0;
    }
    m_playbackRate = rate;
}

void FfmpegPlayer::setFile(const QString &filePath)
{
    QMutexLocker locker(&m_mutex);
    m_filePath = filePath;
    m_seekReqMs = -1;
    qDebug() << "设置播放文件:" << filePath;
}

void FfmpegPlayer::start()
{
    if (m_running) {
        return;
    }
    m_stopReq = false;
    m_running = true;
    qDebug() << "播放器启动";

    if (!openInput()) {
        m_running = false;
        return;
    }

    decodeLoop();
    closeInput();
    m_running = false;
}

void FfmpegPlayer::stop()
{
    {
        QMutexLocker locker(&m_mutex);
        m_stopReq = true;
        m_paused = false;
    }
    m_pauseCond.wakeAll();
    qDebug() << "播放器停止";
}

void FfmpegPlayer::pause(bool paused)
{
    QMutexLocker locker(&m_mutex);
    m_paused = paused;
    if (!m_paused) {
        m_pauseCond.wakeAll();
    }
    qDebug() << (paused ? "播放器暂停" : "播放器继续");
}

void FfmpegPlayer::seekTo(qint64 positionMs)
{
    QMutexLocker locker(&m_mutex);
    m_seekReqMs = positionMs;
    qDebug() << "播放器跳转位置(ms):" << positionMs;
}

bool FfmpegPlayer::openInput()
{
    if (m_filePath.isEmpty()) {
        emit errorOccurred("视频路径为空");
        return false;
    }

    int openRes = avformat_open_input(&m_formatCtx, m_filePath.toUtf8().constData(), nullptr, nullptr);
    if (openRes < 0) {
        emit errorOccurred("打开视频失败");
        qWarning() << "打开视频失败:" << m_filePath << ffmpegError(openRes);
        return false;
    }

    int infoRes = avformat_find_stream_info(m_formatCtx, nullptr);
    if (infoRes < 0) {
        emit errorOccurred("读取视频信息失败");
        qWarning() << "读取视频信息失败:" << ffmpegError(infoRes);
        return false;
    }

    m_videoIndex = -1;
    for (unsigned int i = 0; i < m_formatCtx->nb_streams; ++i) {
        if (m_formatCtx->streams[i]->codecpar->codec_type == AVMEDIA_TYPE_VIDEO) {
            m_videoIndex = static_cast<int>(i);
            break;
        }
    }
    if (m_videoIndex == -1) {
        emit errorOccurred("未找到视频流");
        return false;
    }

    AVCodecParameters *codecpar = m_formatCtx->streams[m_videoIndex]->codecpar;
    const AVCodec *decoder = avcodec_find_decoder(codecpar->codec_id);
    if (!decoder) {
        emit errorOccurred("找不到解码器");
        return false;
    }

    m_codecCtx = avcodec_alloc_context3(decoder);
    if (!m_codecCtx) {
        emit errorOccurred("创建解码器失败");
        return false;
    }

    int paramRes = avcodec_parameters_to_context(m_codecCtx, codecpar);
    if (paramRes < 0) {
        emit errorOccurred("初始化解码器失败");
        qWarning() << "初始化解码器失败:" << ffmpegError(paramRes);
        return false;
    }

    int openDecRes = avcodec_open2(m_codecCtx, decoder, nullptr);
    if (openDecRes < 0) {
        emit errorOccurred("打开解码器失败");
        qWarning() << "打开解码器失败:" << ffmpegError(openDecRes);
        return false;
    }

    m_frame = av_frame_alloc();
    m_packet = av_packet_alloc();

    m_srcW = m_codecCtx->width;
    m_srcH = m_codecCtx->height;
    m_srcFmt = m_codecCtx->pix_fmt;
    m_dstW = m_srcW;
    m_dstH = m_srcH;

    if (m_dstW <= 0 || m_dstH <= 0) {
        emit errorOccurred("视频尺寸无效");
        return false;
    }

    if (av_image_alloc(m_rgbData, m_rgbLinesize, m_dstW, m_dstH,
                       static_cast<AVPixelFormat>(m_dstFmt), 1) < 0) {
        emit errorOccurred("分配播放缓冲失败");
        return false;
    }

    m_swsCtx = sws_getContext(m_srcW, m_srcH, static_cast<AVPixelFormat>(m_srcFmt),
                              m_dstW, m_dstH, static_cast<AVPixelFormat>(m_dstFmt),
                              SWS_BICUBIC, nullptr, nullptr, nullptr);
    if (!m_swsCtx) {
        emit errorOccurred("创建播放转换器失败");
        return false;
    }

    if (m_formatCtx->duration > 0) {
        m_durationMs = m_formatCtx->duration / (AV_TIME_BASE / 1000);
    } else {
        m_durationMs = 0;
    }
    emit durationChanged(m_durationMs);

    return true;
}

void FfmpegPlayer::closeInput()
{
    if (m_rgbData[0]) {
        av_freep(&m_rgbData[0]);
    }
    if (m_swsCtx) {
        sws_freeContext(m_swsCtx);
        m_swsCtx = nullptr;
    }
    if (m_frame) {
        av_frame_free(&m_frame);
    }
    if (m_packet) {
        av_packet_free(&m_packet);
    }
    if (m_codecCtx) {
        avcodec_free_context(&m_codecCtx);
    }
    if (m_formatCtx) {
        avformat_close_input(&m_formatCtx);
    }

    m_videoIndex = -1;
    m_srcW = 0;
    m_srcH = 0;
    m_srcFmt = AV_PIX_FMT_NONE;
    m_dstW = 0;
    m_dstH = 0;
    m_durationMs = 0;
}

void FfmpegPlayer::decodeLoop()
{
    AVRational timeBase = m_formatCtx->streams[m_videoIndex]->time_base;
    AVRational frameRate = m_formatCtx->streams[m_videoIndex]->avg_frame_rate;
    double fps = 0.0;
    if (frameRate.num > 0 && frameRate.den > 0) {
        fps = av_q2d(frameRate);
    }
    if (fps <= 0.0) {
        fps = 25.0;
    }

    QElapsedTimer tick;
    tick.start();

    while (true) {
        {
            QMutexLocker locker(&m_mutex);
            if (m_stopReq) {
                break;
            }
            if (m_paused) {
                m_pauseCond.wait(&m_mutex, 50);
                continue;
            }
            if (m_seekReqMs >= 0) {
                const qint64 target = m_seekReqMs;
                m_seekReqMs = -1;
                const int64_t seekTs = av_rescale_q(target, AVRational{1, 1000}, timeBase);
                av_seek_frame(m_formatCtx, m_videoIndex, seekTs, AVSEEK_FLAG_BACKWARD);
                avcodec_flush_buffers(m_codecCtx);
            }
        }

        if (av_read_frame(m_formatCtx, m_packet) < 0) {
            emit playbackFinished();
            break;
        }

        if (m_packet->stream_index != m_videoIndex) {
            av_packet_unref(m_packet);
            continue;
        }

        if (avcodec_send_packet(m_codecCtx, m_packet) == 0) {
            while (true) {
                int res = avcodec_receive_frame(m_codecCtx, m_frame);
                if (res == AVERROR(EAGAIN) || res == AVERROR_EOF) {
                    break;
                }
                if (res < 0) {
                    break;
                }

                sws_scale(m_swsCtx, m_frame->data, m_frame->linesize, 0, m_srcH,
                          m_rgbData, m_rgbLinesize);

                QImage image(m_rgbData[0], m_dstW, m_dstH, m_rgbLinesize[0], QImage::Format_RGB888);
                emit frameReady(image.copy());

                const qint64 ptsMs = framePtsMs(m_frame);
                emit positionChanged(ptsMs);

                const double delayMs = 1000.0 / fps / m_playbackRate;
                const qint64 elapsed = tick.elapsed();
                if (elapsed < delayMs) {
                    QThread::msleep(static_cast<unsigned long>(delayMs - elapsed));
                }
                tick.restart();
            }
        }

        av_packet_unref(m_packet);
    }
}

int64_t FfmpegPlayer::framePtsMs(const AVFrame *frame) const
{
    if (!frame || m_videoIndex < 0 || !m_formatCtx) {
        return 0;
    }
    int64_t pts = frame->best_effort_timestamp;
    AVRational timeBase = m_formatCtx->streams[m_videoIndex]->time_base;
    if (pts == AV_NOPTS_VALUE) {
        return 0;
    }
    return av_rescale_q(pts, timeBase, AVRational{1, 1000});
}
