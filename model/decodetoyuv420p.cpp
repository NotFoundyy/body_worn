#include "decodetoyuv420p.h"

DecodeToYUV420P::DecodeToYUV420P()
{
    this->videoIndex = -1;
    this->toH264 = new EncodeToH264();
}

DecodeToYUV420P::~DecodeToYUV420P()
{
    delete this->toH264;
}

void DecodeToYUV420P::setOutputDir(const QString &dir)
{
    this->outputDir = dir;
}

int DecodeToYUV420P::openVideo(QString video_path)
{
    this->pFormatContext = avformat_alloc_context();
    int res = avformat_open_input(&this->pFormatContext, video_path.toUtf8(), nullptr, nullptr);
    if(res != 0){
        qDebug() << "open_input fail";
        return -1;
    }
    return 0;
}

int DecodeToYUV420P::findVideoStream()
{
    int res = avformat_find_stream_info(this->pFormatContext, nullptr);
    if(res < 0){
        qDebug() << "find_stream_info fail";
        return -1;
    }
    for (int i = 0;i < this->pFormatContext->nb_streams;i++) {
        if(this->pFormatContext->streams[i]->codecpar->codec_type == AVMEDIA_TYPE_VIDEO){
            this->videoIndex = i;
            break;
        }
    }
    if(this->videoIndex == -1){
        qDebug() << "find_stream index fail";
        return -1;
    }
    return 0;
}

int DecodeToYUV420P::openDecode()
{
    AVCodecParameters *codecpar = this->pFormatContext->streams[videoIndex]->codecpar;
    this->decoder = avcodec_find_decoder(codecpar->codec_id);
    if(nullptr == this->decoder){
        qDebug() << "find_decoder fail";
        return -1;
    }

    this->pCodeContext = avcodec_alloc_context3(this->decoder);
    if (!this->pCodeContext) {
        qDebug() << "avcodec_alloc_context3 fail";
        return -1;
    }
    int res = avcodec_parameters_to_context(this->pCodeContext, codecpar);
    if (res < 0) {
        qDebug() << "avcodec_parameters_to_context fail";
        return -1;
    }

    res = avcodec_open2(this->pCodeContext, this->decoder, nullptr);
    if(res != 0){
        qDebug() << "avcodec_open2 fail";
        return -1;
    }
    return 0;
}

void DecodeToYUV420P::prepareData()
{
    this->pkt = av_packet_alloc();

    this->picture = av_frame_alloc();
    this->yuvPicture = av_frame_alloc();

    this->picture->width = this->pCodeContext->width;
    this->picture->height = this->pCodeContext->height;
    this->picture->format = this->pCodeContext->pix_fmt;

    this->yuvPicture->width = this->pCodeContext->width;
    this->yuvPicture->height = this->pCodeContext->height;
    this->yuvPicture->format = AV_PIX_FMT_YUV420P;

    int numyuv = av_image_get_buffer_size(AV_PIX_FMT_YUV420P, this->pCodeContext->width, this->pCodeContext->height, 1);
    this->yuvbuffer = (uint8_t *)av_malloc(numyuv);
    av_image_fill_arrays(this->yuvPicture->data, this->yuvPicture->linesize, this->yuvbuffer,
                         AV_PIX_FMT_YUV420P, this->pCodeContext->width, this->pCodeContext->height, 1);
    this->yuvpSWscontext = sws_getContext(this->pCodeContext->width, this->pCodeContext->height, this->pCodeContext->pix_fmt,
                                          this->pCodeContext->width, this->pCodeContext->height, AV_PIX_FMT_YUV420P,
                                          SWS_BICUBIC, nullptr, nullptr, nullptr);

    this->toH264->setWH(this->pCodeContext->width, this->pCodeContext->height);
    this->toH264->setOutputDir(this->outputDir);
    this->toH264->prepareEncoder();
}

void DecodeToYUV420P::decodeYUV420P()
{
    int count = 0;
    qDebug() << "width:" << this->pCodeContext->width << ";height:" << this->pCodeContext->height;
    while(av_read_frame(this->pFormatContext, this->pkt) == 0){
        if(this->pkt->stream_index == this->videoIndex){
            if (avcodec_send_packet(this->pCodeContext, this->pkt) == 0) {
                while (true) {
                    int res = avcodec_receive_frame(this->pCodeContext, this->picture);
                    if (res == AVERROR(EAGAIN) || res == AVERROR_EOF) {
                        break;
                    }
                    if (res < 0) {
                        break;
                    }
                    sws_scale(this->yuvpSWscontext, this->picture->data, this->picture->linesize, 0, this->picture->height,
                              this->yuvPicture->data, this->yuvPicture->linesize);

                    this->toH264->encodeFrame(this->yuvPicture);
                    ++count;
                }
            }
        }
        av_packet_unref(this->pkt);
    }
    avcodec_send_packet(this->pCodeContext, nullptr);
    while (true) {
        int res = avcodec_receive_frame(this->pCodeContext, this->picture);
        if (res == AVERROR(EAGAIN) || res == AVERROR_EOF) {
            break;
        }
        if (res < 0) {
            break;
        }
        sws_scale(this->yuvpSWscontext, this->picture->data, this->picture->linesize, 0, this->picture->height,
                  this->yuvPicture->data, this->yuvPicture->linesize);
        this->toH264->encodeFrame(this->yuvPicture);
        ++count;
    }
    qDebug() << "all count:" << count;
    this->toH264->writeTailer();
    avformat_close_input(&this->pFormatContext);
}
