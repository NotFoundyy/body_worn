#include "trancecode.h"

TranceCode::TranceCode(QString sourcePath, QString destPath)
    : sourcePath(sourcePath)
    , destPath(destPath)
    , pFormatContext(nullptr)
    , destpFormatContext(nullptr)
    , oformat(nullptr)
    , video_index(-1)
    , pkt(av_packet_alloc())
    , newStream(nullptr)
{
}

TranceCode::~TranceCode()
{
    cleanup();
}

bool TranceCode::initDecode()
{
    if (sourcePath.isEmpty()) {
        qWarning() << "转码源路径为空";
        return false;
    }
    pFormatContext = avformat_alloc_context();
    if (!pFormatContext) {
        qWarning() << "分配解封装上下文失败";
        return false;
    }

    const int res = avformat_open_input(&pFormatContext, sourcePath.toUtf8().constData(), nullptr, nullptr);
    if (res != 0) {
        qWarning() << "open_input fail:" << res;
        return false;
    }

    const int infoRes = avformat_find_stream_info(pFormatContext, nullptr);
    if (infoRes < 0) {
        qWarning() << "find_stream_info fail:" << infoRes;
        return false;
    }

    for (unsigned int i = 0; i < pFormatContext->nb_streams; i++) {
        if (AVMEDIA_TYPE_VIDEO == pFormatContext->streams[i]->codecpar->codec_type) {
            video_index = static_cast<int>(i);
            break;
        }
    }
    if (video_index == -1) {
        qWarning() << "未找到视频流";
        return false;
    }

    return true;
}

bool TranceCode::initEncode()
{
    if (!pFormatContext || video_index < 0) {
        qWarning() << "解封装未初始化，无法转码";
        return false;
    }

    destpFormatContext = avformat_alloc_context();
    if (!destpFormatContext) {
        qWarning() << "分配封装上下文失败";
        return false;
    }

    oformat = av_guess_format(nullptr, destPath.toUtf8().constData(), nullptr);
    if (!oformat) {
        qWarning() << "guess_format fail";
        return false;
    }
    destpFormatContext->oformat = oformat;

    const int openRes = avio_open(&destpFormatContext->pb, destPath.toUtf8().constData(), AVIO_FLAG_WRITE);
    if (openRes < 0) {
        qWarning() << "avio_open fail:" << openRes;
        return false;
    }

    newStream = avformat_new_stream(destpFormatContext, nullptr);
    if (!newStream) {
        qWarning() << "newStream fail";
        return false;
    }

    const int paramRes = avcodec_parameters_copy(newStream->codecpar, pFormatContext->streams[video_index]->codecpar);
    newStream->codecpar->codec_tag = 0;
    newStream->codecpar->codec_type = AVMEDIA_TYPE_VIDEO;
    if (paramRes < 0) {
        qWarning() << "avcodec_parameters_copy fail:" << paramRes;
        return false;
    }

    const int headerRes = avformat_write_header(destpFormatContext, nullptr);
    if (headerRes < 0) {
        qWarning() << "avformat_write_header fail:" << headerRes;
        return false;
    }

    return true;
}

bool TranceCode::trance()
{
    if (!pFormatContext || !destpFormatContext || !newStream || !pkt) {
        qWarning() << "转码条件未就绪，终止";
        return false;
    }

    int framecount = 0;
    while (av_read_frame(pFormatContext, pkt) == 0) {
        if (pkt->stream_index == video_index) {
            framecount++;
            if (pkt->pts == AV_NOPTS_VALUE) {
                AVRational time_base1 = pFormatContext->streams[video_index]->time_base;
                int64_t duration = static_cast<int64_t>((double)AV_TIME_BASE / av_q2d(pFormatContext->streams[video_index]->r_frame_rate));
                pkt->pts = static_cast<int64_t>((double)(framecount * duration) / (double)(av_q2d(time_base1) * AV_TIME_BASE));
                pkt->dts = pkt->pts;
                pkt->duration = static_cast<int64_t>(duration / (double)(av_q2d(time_base1) * AV_TIME_BASE));
            } else if (pkt->pts < pkt->dts) {
                av_packet_unref(pkt);
                continue;
            }
            pkt->pts = av_rescale_q_rnd(pkt->pts,
                                        pFormatContext->streams[video_index]->time_base,
                                        newStream->time_base,
                                        static_cast<AVRounding>(AV_ROUND_INF | AV_ROUND_PASS_MINMAX));
            pkt->dts = av_rescale_q_rnd(pkt->dts,
                                        pFormatContext->streams[video_index]->time_base,
                                        newStream->time_base,
                                        static_cast<AVRounding>(AV_ROUND_INF | AV_ROUND_PASS_MINMAX));
            pkt->duration = av_rescale_q(pkt->duration,
                                         pFormatContext->streams[video_index]->time_base,
                                         newStream->time_base);
            pkt->pos = -1;
            pkt->flags |= AV_PKT_FLAG_KEY;
            pkt->stream_index = 0;

            const int writeRes = av_interleaved_write_frame(destpFormatContext, pkt);
            if (writeRes < 0) {
                qWarning() << "写入帧失败:" << writeRes;
                av_packet_unref(pkt);
                cleanup();
                return false;
            }
        }
        av_packet_unref(pkt);
    }

    av_write_trailer(destpFormatContext);
    cleanup();
    return true;
}

void TranceCode::cleanup()
{
    if (pFormatContext) {
        avformat_close_input(&pFormatContext);
        pFormatContext = nullptr;
    }
    if (destpFormatContext) {
        if (destpFormatContext->pb) {
            avio_close(destpFormatContext->pb);
            destpFormatContext->pb = nullptr;
        }
        avformat_free_context(destpFormatContext);
        destpFormatContext = nullptr;
    }
    if (pkt) {
        av_packet_free(&pkt);
    }
    newStream = nullptr;
    oformat = nullptr;
    video_index = -1;
}
