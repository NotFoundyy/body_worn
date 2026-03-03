#include "encodetoh264.h"

#include <QDateTime>
#include <QDir>

EncodeToH264::EncodeToH264()
{
    this->pkt = av_packet_alloc();
    this->pkt_index = 0;
    this->width = 0;
    this->height = 0;
}

void EncodeToH264::setOutputDir(const QString &dir)
{
    this->outputDir = dir;
}

void EncodeToH264::prepareEncoder()
{
    this->pFormatContext = avformat_alloc_context();

    QString baseDir = this->outputDir;
    if (baseDir.isEmpty()) {
        baseDir = QDir::currentPath();
    }
    QDir dir(baseDir);
    if (!dir.exists()) {
        dir.mkpath(".");
    }

    QString video_name = QDateTime::currentDateTime().toString("yyyyMMdd_hhmmss") + ".h264";
    QString fullPath = dir.filePath(video_name);

    this->outFormat = av_guess_format(nullptr, fullPath.toUtf8(), nullptr);
    if (nullptr == this->outFormat) {
        qDebug() << "av_guess_format fail";
        return;
    }
    this->pFormatContext->oformat = this->outFormat;

    int res = avio_open(&this->pFormatContext->pb, fullPath.toUtf8(), AVIO_FLAG_WRITE);
    if (res < 0) {
        qDebug() << "avio_open fail, unable to open file:" << fullPath;
        return;
    }

    this->newStream = avformat_new_stream(this->pFormatContext, nullptr);
    if (nullptr == this->newStream) {
        qDebug() << "avformat_new_stream fail";
        return;
    }

    this->encoder = avcodec_find_encoder(this->outFormat->video_codec);
    if (nullptr == this->encoder) {
        qDebug() << "find_encoder fail";
        return;
    }

    this->pCodecContext = avcodec_alloc_context3(this->encoder);
    if (!this->pCodecContext) {
        qDebug() << "avcodec_alloc_context3 fail";
        return;
    }
    this->pCodecContext->width = this->width;
    this->pCodecContext->height = this->height;
    this->pCodecContext->time_base = {1, 25};
    this->pCodecContext->bit_rate = 400000;
    this->pCodecContext->framerate = {25, 1};
    this->pCodecContext->gop_size = 10;

    this->pCodecContext->qmax = 51;
    this->pCodecContext->qmin = 10;
    this->pCodecContext->max_b_frames = 0;
    this->pCodecContext->codec_type = AVMEDIA_TYPE_VIDEO;
    this->pCodecContext->pix_fmt = AV_PIX_FMT_YUV420P;

    res = avcodec_open2(this->pCodecContext, this->encoder, nullptr);
    if (res < 0) {
        return;
    }

    res = avcodec_parameters_from_context(this->newStream->codecpar, this->pCodecContext);
    if (res < 0) {
        qDebug() << "avcodec_parameters_from_context fail";
        return;
    }
    this->newStream->time_base = this->pCodecContext->time_base;

    res = avformat_write_header(this->pFormatContext, nullptr);
    if (res < 0) {
        qDebug() << "avformat_write_header fail";
        return;
    }
}

void EncodeToH264::encodeFrame(AVFrame *yuvFrame)
{
    int res = avcodec_send_frame(this->pCodecContext, yuvFrame);
    if(res < 0){
        qDebug() << "avcodec_send_frame fail";
        return;
    }

    while(res >= 0){
        yuvFrame->pts = this->pkt_index++;
        res = avcodec_receive_packet(this->pCodecContext, this->pkt);
        if(res == AVERROR(EAGAIN) || res == AVERROR_EOF){
            break;
        }
        res = av_interleaved_write_frame(this->pFormatContext, this->pkt);
        if(res == 0){
        }
    }
    av_packet_unref(this->pkt);
}

void EncodeToH264::writeTailer()
{
    av_write_trailer(this->pFormatContext);

    avio_close(this->pFormatContext->pb);

    avformat_free_context(this->pFormatContext);
}

void EncodeToH264::setWH(int w, int h)
{
    this->width = w;
    this->height = h;
}
