#pragma execution_character_set("utf-8")

#include "camera_preview.h"

#include "ffmpeg_manager.h"

#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QMutexLocker>

extern "C"
{
    #include "libavcodec/avcodec.h"
    #include "libavdevice/avdevice.h"
    #include "libavformat/avformat.h"
    #include "libavutil/imgutils.h"
    #include "libavutil/opt.h"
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

CameraPreview::CameraPreview(QObject *parent)
    : QObject(parent)
    , m_running(false)
    , m_recording(false)
    , m_requestedSegmentSeconds(30)
    , m_requestedRotate180(true)
    , m_segmentSeconds(30)
    , m_recordRotate180(true)
    , m_outFmtCtx(nullptr)
    , m_encCtx(nullptr)
    , m_outStream(nullptr)
    , m_swsRecordCtx(nullptr)
    , m_recordFrame(nullptr)
    , m_flipFrame(nullptr)
    , m_recordPkt(nullptr)
    , m_recordPts(0)
    , m_recordW(0)
    , m_recordH(0)
    , m_recordSrcFmt(AV_PIX_FMT_NONE)
{
}

void CameraPreview::setDeviceName(const QString &deviceName)
{
    m_deviceName = deviceName;
}

void CameraPreview::enableRecording(const QString &outputDir, int segmentSeconds, bool rotate180)
{
    {
        QMutexLocker locker(&m_recordMutex);
        m_requestedOutputDir = outputDir;
        m_requestedSegmentSeconds = segmentSeconds > 0 ? segmentSeconds : 30;
        m_requestedRotate180 = rotate180;
        m_recording = true;
    }
    qDebug() << "启用录制请求，输出目录:" << outputDir;
}

void CameraPreview::disableRecording()
{
    {
        QMutexLocker locker(&m_recordMutex);
        m_recording = false;
    }
    qDebug() << "停止录制请求";
}

void CameraPreview::start()
{
    //避免重复启动
    if (m_running) {
        return;
    }
    m_running = true;

    avdevice_register_all();
    const AVInputFormat *inputFormat = av_find_input_format("dshow");
    if (!inputFormat) {
        emit errorOccurred("无法找到摄像头输入格式");
        m_running = false;
        return;
    }

    QString device = m_deviceName;
    if (device.isEmpty()) {
        device = FfmpegManager::instance().cameraDeviceName();
    }
    if (device.isEmpty()) {
        device = QStringLiteral("Integrated Camera");
    }
    const QString inputName = device.startsWith("video=") ? device : QStringLiteral("video=%1").arg(device);
    qDebug() << "启动摄像头预览:" << inputName;

    AVFormatContext *formatContext = nullptr;
    AVDictionary *options = nullptr;
    av_dict_set(&options, "video_size", "1280x720", 0);
    av_dict_set(&options, "framerate", "30", 0);
    av_dict_set(&options, "pixel_format", "yuyv422", 0);
    int openRes = avformat_open_input(&formatContext, inputName.toUtf8().constData(), inputFormat, &options);
    av_dict_free(&options);
    if (openRes != 0) {
        qWarning() << "打开摄像头失败，尝试 mjpeg:" << inputName;
        options = nullptr;
        av_dict_set(&options, "video_size", "1280x720", 0);
        av_dict_set(&options, "framerate", "30", 0);
        av_dict_set(&options, "pixel_format", "mjpeg", 0);
        openRes = avformat_open_input(&formatContext, inputName.toUtf8().constData(), inputFormat, &options);
        av_dict_free(&options);
    }
    if (openRes != 0) {
        qWarning() << "打开摄像头失败，尝试默认格式:" << inputName;
        options = nullptr;
        av_dict_set(&options, "video_size", "1280x720", 0);
        av_dict_set(&options, "framerate", "30", 0);
        openRes = avformat_open_input(&formatContext, inputName.toUtf8().constData(), inputFormat, &options);
        av_dict_free(&options);
    }
    if (openRes != 0) {
        qWarning() << "打开摄像头失败:" << inputName << ffmpegError(openRes);
        emit errorOccurred("打开摄像头失败");
        m_running = false;
        return;
    }

    int infoRes = avformat_find_stream_info(formatContext, nullptr);
    if (infoRes < 0) {
        qWarning() << "读取摄像头信息失败" << ffmpegError(infoRes);
        emit errorOccurred("读取摄像头信息失败");
        avformat_close_input(&formatContext);
        m_running = false;
        return;
    }

    int videoIndex = -1;
    for (unsigned int i = 0; i < formatContext->nb_streams; ++i) {
        if (formatContext->streams[i]->codecpar->codec_type == AVMEDIA_TYPE_VIDEO) {
            videoIndex = static_cast<int>(i);
            break;
        }
    }
    if (videoIndex == -1) {
        qWarning() << "未找到视频流";
        emit errorOccurred("未找到视频流");
        avformat_close_input(&formatContext);
        m_running = false;
        return;
    }

    AVCodecParameters *codecpar = formatContext->streams[videoIndex]->codecpar;
    const AVCodec *decoder = avcodec_find_decoder(codecpar->codec_id);
    if (!decoder) {
        qWarning() << "找不到解码器";
        emit errorOccurred("找不到解码器");
        avformat_close_input(&formatContext);
        m_running = false;
        return;
    }

    AVCodecContext *codecContext = avcodec_alloc_context3(decoder);
    if (!codecContext) {
        qWarning() << "创建解码器失败";
        emit errorOccurred("创建解码器失败");
        avformat_close_input(&formatContext);
        m_running = false;
        return;
    }

    int paramRes = avcodec_parameters_to_context(codecContext, codecpar);
    if (paramRes < 0) {
        qWarning() << "初始化解码器失败" << ffmpegError(paramRes);
        emit errorOccurred("初始化解码器失败");
        avcodec_free_context(&codecContext);
        avformat_close_input(&formatContext);
        m_running = false;
        return;
    }

    int openDecRes = avcodec_open2(codecContext, decoder, nullptr);
    if (openDecRes < 0) {
        qWarning() << "打开解码器失败" << ffmpegError(openDecRes);
        emit errorOccurred("打开解码器失败");
        avcodec_free_context(&codecContext);
        avformat_close_input(&formatContext);
        m_running = false;
        return;
    }

    AVPacket *packet = av_packet_alloc();
    AVFrame *frame = av_frame_alloc();

    SwsContext *swsPreviewCtx = nullptr;
    int previewW = 0;
    int previewH = 0;
    AVPixelFormat previewFmt = AV_PIX_FMT_NONE;
    const AVPixelFormat dstPreviewFmt = AV_PIX_FMT_RGB24;
    uint8_t *previewData[4] = {nullptr, nullptr, nullptr, nullptr};
    int previewLinesize[4] = {0, 0, 0, 0};

    while (m_running && av_read_frame(formatContext, packet) == 0) {
        if (packet->stream_index == videoIndex) {
            if (avcodec_send_packet(codecContext, packet) == 0) {
                while (m_running) {
                    int res = avcodec_receive_frame(codecContext, frame);
                    if (res == AVERROR(EAGAIN) || res == AVERROR_EOF) {
                        break;
                    }
                    if (res < 0) {
                        break;
                    }

                    const int srcW = frame->width;
                    const int srcH = frame->height;
                    const AVPixelFormat srcFmt = static_cast<AVPixelFormat>(frame->format);
                    if (srcW <= 0 || srcH <= 0) {
                        break;
                    }

                    if (srcW != previewW || srcH != previewH || srcFmt != previewFmt) {
                        if (swsPreviewCtx) {
                            sws_freeContext(swsPreviewCtx);
                            swsPreviewCtx = nullptr;
                        }
                        if (previewData[0]) {
                            av_freep(&previewData[0]);
                        }
                        previewW = srcW;
                        previewH = srcH;
                        previewFmt = srcFmt;
                        if (av_image_alloc(previewData, previewLinesize, srcW, srcH, dstPreviewFmt, 1) < 0) {
                            qWarning() << "预览缓冲分配失败";
                            break;
                        }
                        swsPreviewCtx = sws_getContext(srcW, srcH, srcFmt,
                                                       srcW, srcH, dstPreviewFmt,
                                                       SWS_BICUBIC, nullptr, nullptr, nullptr);
                        const char *fmtName = av_get_pix_fmt_name(srcFmt);
                        qDebug() << "格式变化:" << srcW << "x" << srcH
                                 << "format:" << (fmtName ? fmtName : "unknown")
                                 << "linesize:" << frame->linesize[0] << frame->linesize[1] << frame->linesize[2];
                    }

                    if (swsPreviewCtx && previewData[0]) {
                        sws_scale(swsPreviewCtx, frame->data, frame->linesize, 0, srcH,
                                  previewData, previewLinesize);
                        QImage image(previewData[0], srcW, srcH, previewLinesize[0], QImage::Format_RGB888);
                        emit frameReady(image.copy());
                    }

                    bool recordRequested = false;
                    QString recordOutputDir;
                    int segmentSeconds = 30;
                    bool rotate180 = false;
                    {
                        QMutexLocker locker(&m_recordMutex);
                        recordRequested = m_recording;
                        recordOutputDir = m_requestedOutputDir;
                        segmentSeconds = m_requestedSegmentSeconds;
                        rotate180 = m_requestedRotate180;
                    }

                    if (recordRequested) {
                        if (!m_outFmtCtx ||
                            srcW != m_recordW ||
                            srcH != m_recordH ||
                            srcFmt != m_recordSrcFmt ||
                            rotate180 != m_recordRotate180 ||
                            recordOutputDir != m_outputDir ||
                            (m_segmentTimer.isValid() && m_segmentTimer.elapsed() >= segmentSeconds * 1000)) {
                            openRecorder(srcW, srcH, srcFmt, recordOutputDir, rotate180, segmentSeconds);
                        }

                        if (m_outFmtCtx && m_swsRecordCtx && m_recordFrame) {
                            sws_scale(m_swsRecordCtx, frame->data, frame->linesize, 0, srcH,
                                      m_recordFrame->data, m_recordFrame->linesize);

                            AVFrame *encodeFrame = m_recordFrame;
                            if (m_recordRotate180 && m_flipFrame) {
                                rotate180Yuv420p(m_recordFrame, m_flipFrame);
                                encodeFrame = m_flipFrame;
                            }

                            encodeFrame->pts = m_recordPts++;
                            int sendRes = avcodec_send_frame(m_encCtx, encodeFrame);
                            if (sendRes >= 0) {
                                while (sendRes >= 0) {
                                    sendRes = avcodec_receive_packet(m_encCtx, m_recordPkt);
                                    if (sendRes == AVERROR(EAGAIN) || sendRes == AVERROR_EOF) {
                                        break;
                                    }
                                    if (sendRes < 0) {
                                        break;
                                    }
                                    av_packet_rescale_ts(m_recordPkt, m_encCtx->time_base, m_outStream->time_base);
                                    m_recordPkt->stream_index = m_outStream->index;
                                    av_interleaved_write_frame(m_outFmtCtx, m_recordPkt);
                                    av_packet_unref(m_recordPkt);
                                }
                            }
                        }
                    } else if (m_outFmtCtx) {
                        closeRecorder();
                    }
                }
            }
        }
        av_packet_unref(packet);
    }

    if (swsPreviewCtx) {
        sws_freeContext(swsPreviewCtx);
    }
    if (previewData[0]) {
        av_freep(&previewData[0]);
    }
    av_frame_free(&frame);
    av_packet_free(&packet);
    avcodec_free_context(&codecContext);
    avformat_close_input(&formatContext);

    closeRecorder();

    m_running = false;
}

void CameraPreview::stop()
{
    m_running = false;
    qDebug() << "摄像头预览停止";
}

void CameraPreview::openRecorder(int width, int height, int srcFmt, const QString &outputDir, bool rotate180, int segmentSeconds)
{
    closeRecorder();

    if (outputDir.trimmed().isEmpty()) {
        qWarning() << "录制路径为空，跳过录制";
        return;
    }

    m_outputDir = outputDir;
    m_recordRotate180 = rotate180;
    m_segmentSeconds = segmentSeconds > 0 ? segmentSeconds : 30;
    QString baseDir = m_outputDir.isEmpty() ? QDir::currentPath() : m_outputDir;
    QDir dir(baseDir);
    if (!dir.exists()) {
        dir.mkpath(".");
    }

    const QString name = QDateTime::currentDateTime().toString("yyyyMMddhhmmss") + ".mp4";
    const QString filePath = dir.filePath(name);

    int outRes = avformat_alloc_output_context2(&m_outFmtCtx, nullptr, "mp4", filePath.toUtf8().constData());
    if (outRes < 0 || !m_outFmtCtx) {
        emit recordError("创建录制输出失败");
        qWarning() << "创建录制输出失败:" << ffmpegError(outRes);
        return;
    }

    const AVCodec *encoder = avcodec_find_encoder(AV_CODEC_ID_H264);
    if (!encoder) {
        emit recordError("找不到 H264 编码器");
        qWarning() << "找不到 H264 编码器";
        return;
    }

    m_encCtx = avcodec_alloc_context3(encoder);
    if (!m_encCtx) {
        emit recordError("创建编码器失败");
        qWarning() << "创建编码器失败";
        return;
    }

    m_encCtx->width = width;
    m_encCtx->height = height;
    m_encCtx->time_base = {1, 30};
    m_encCtx->framerate = {30, 1};
    m_encCtx->gop_size = 30;
    m_encCtx->max_b_frames = 0;
    m_encCtx->pix_fmt = AV_PIX_FMT_YUV420P;
    m_encCtx->bit_rate = 2000000;

    if (m_outFmtCtx->oformat->flags & AVFMT_GLOBALHEADER) {
        m_encCtx->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
    }

    AVDictionary *opt = nullptr;
    av_dict_set(&opt, "preset", "veryfast", 0);
    av_dict_set(&opt, "tune", "zerolatency", 0);
    int encOpenRes = avcodec_open2(m_encCtx, encoder, &opt);
    if (encOpenRes < 0) {
        av_dict_free(&opt);
        emit recordError("打开编码器失败");
        qWarning() << "打开编码器失败:" << ffmpegError(encOpenRes);
        return;
    }
    av_dict_free(&opt);

    m_outStream = avformat_new_stream(m_outFmtCtx, nullptr);
    if (!m_outStream) {
        emit recordError("创建输出流失败");
        qWarning() << "创建输出流失败";
        return;
    }

    int paramRes = avcodec_parameters_from_context(m_outStream->codecpar, m_encCtx);
    if (paramRes < 0) {
        emit recordError("写入编码参数失败");
        qWarning() << "写入编码参数失败:" << ffmpegError(paramRes);
        return;
    }
    m_outStream->time_base = m_encCtx->time_base;

    int ioRes = avio_open(&m_outFmtCtx->pb, filePath.toUtf8().constData(), AVIO_FLAG_WRITE);
    if (ioRes < 0) {
        emit recordError("打开录制文件失败");
        qWarning() << "打开录制文件失败:" << ffmpegError(ioRes) << filePath;
        return;
    }

    AVDictionary *muxOpt = nullptr;
    av_dict_set(&muxOpt, "movflags", "+faststart", 0);
    int headerRes = avformat_write_header(m_outFmtCtx, &muxOpt);
    av_dict_free(&muxOpt);
    if (headerRes < 0) {
        emit recordError("写入录制头失败");
        qWarning() << "写入录制头失败:" << ffmpegError(headerRes);
        return;
    }

    m_recordFrame = av_frame_alloc();
    m_recordFrame->format = AV_PIX_FMT_YUV420P;
    m_recordFrame->width = width;
    m_recordFrame->height = height;
    int allocRes = av_image_alloc(m_recordFrame->data, m_recordFrame->linesize, width, height, AV_PIX_FMT_YUV420P, 1);
    if (allocRes < 0) {
        emit recordError("分配录制缓冲失败");
        qWarning() << "分配录制缓冲失败:" << ffmpegError(allocRes);
        return;
    }

    if (m_recordRotate180) {
        m_flipFrame = av_frame_alloc();
        m_flipFrame->format = AV_PIX_FMT_YUV420P;
        m_flipFrame->width = width;
        m_flipFrame->height = height;
        int flipRes = av_image_alloc(m_flipFrame->data, m_flipFrame->linesize, width, height, AV_PIX_FMT_YUV420P, 1);
        if (flipRes < 0) {
            emit recordError("分配翻转缓冲失败");
            qWarning() << "分配翻转缓冲失败:" << ffmpegError(flipRes);
            return;
        }
    }

    m_swsRecordCtx = sws_getContext(width, height, static_cast<AVPixelFormat>(srcFmt),
                                    width, height, AV_PIX_FMT_YUV420P,
                                    SWS_BICUBIC, nullptr, nullptr, nullptr);
    if (!m_swsRecordCtx) {
        emit recordError("创建录制转换器失败");
        qWarning() << "创建录制转换器失败";
        return;
    }

    m_recordPkt = av_packet_alloc();
    m_recordPts = 0;
    m_recordW = width;
    m_recordH = height;
    m_recordSrcFmt = srcFmt;
    m_currentFile = filePath;
    m_segmentTimer.restart();

    qDebug() << "开始新录制段:" << m_currentFile;
    emit recordFileStarted(m_currentFile);
}

void CameraPreview::closeRecorder()
{
    if (!m_outFmtCtx) {
        return;
    }

    if (m_encCtx) {
        avcodec_send_frame(m_encCtx, nullptr);
        while (avcodec_receive_packet(m_encCtx, m_recordPkt) == 0) {
            av_packet_rescale_ts(m_recordPkt, m_encCtx->time_base, m_outStream->time_base);
            m_recordPkt->stream_index = m_outStream->index;
            av_interleaved_write_frame(m_outFmtCtx, m_recordPkt);
            av_packet_unref(m_recordPkt);
        }
    }

    av_write_trailer(m_outFmtCtx);
    if (m_outFmtCtx->pb) {
        avio_closep(&m_outFmtCtx->pb);
    }

    if (m_recordPkt) {
        av_packet_free(&m_recordPkt);
    }
    if (m_recordFrame) {
        av_freep(&m_recordFrame->data[0]);
        av_frame_free(&m_recordFrame);
    }
    if (m_flipFrame) {
        av_freep(&m_flipFrame->data[0]);
        av_frame_free(&m_flipFrame);
    }
    if (m_swsRecordCtx) {
        sws_freeContext(m_swsRecordCtx);
        m_swsRecordCtx = nullptr;
    }
    if (m_encCtx) {
        avcodec_free_context(&m_encCtx);
    }
    if (m_outFmtCtx) {
        avformat_free_context(m_outFmtCtx);
    }

    if (!m_currentFile.isEmpty()) {
        QFileInfo info(m_currentFile);
        if (info.exists() && info.size() > 0) {
            emit recordFileSaved(m_currentFile);
        } else {
            qWarning() << "录制文件为空或不存在:" << m_currentFile;
        }
        m_currentFile.clear();
    }

    m_outFmtCtx = nullptr;
    m_outStream = nullptr;
    m_encCtx = nullptr;
    m_recordFrame = nullptr;
    m_flipFrame = nullptr;
    m_recordW = 0;
    m_recordH = 0;
    m_recordSrcFmt = AV_PIX_FMT_NONE;
    m_recordPts = 0;
}

void CameraPreview::rotate180Yuv420p(const AVFrame *src, AVFrame *dst)
{
    const int w = src->width;
    const int h = src->height;

    //Y平面
    for (int y = 0; y < h; ++y) {
        const uint8_t *srcRow = src->data[0] + (h - 1 - y) * src->linesize[0];
        uint8_t *dstRow = dst->data[0] + y * dst->linesize[0];
        for (int x = 0; x < w; ++x) {
            dstRow[x] = srcRow[w - 1 - x];
        }
    }

    const int hw = w / 2;
    const int hh = h / 2;
    //U平面
    for (int y = 0; y < hh; ++y) {
        const uint8_t *srcRow = src->data[1] + (hh - 1 - y) * src->linesize[1];
        uint8_t *dstRow = dst->data[1] + y * dst->linesize[1];
        for (int x = 0; x < hw; ++x) {
            dstRow[x] = srcRow[hw - 1 - x];
        }
    }

    //V平面
    for (int y = 0; y < hh; ++y) {
        const uint8_t *srcRow = src->data[2] + (hh - 1 - y) * src->linesize[2];
        uint8_t *dstRow = dst->data[2] + y * dst->linesize[2];
        for (int x = 0; x < hw; ++x) {
            dstRow[x] = srcRow[hw - 1 - x];
        }
    }
}
