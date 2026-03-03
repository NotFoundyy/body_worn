#ifndef DECODETOYUV420P_H
#define DECODETOYUV420P_H

#include <QString>
#include <QDebug>
#include <QImage>
#include "encodetoh264.h"

extern "C"
{
    #include "libavcodec/avcodec.h"
    #include "libavdevice/avdevice.h"
    #include "libavfilter/avfilter.h"
    #include "libavformat/avformat.h"
    #include "libavutil/avutil.h"
    #include "libavutil/imgutils.h"
    #include "libswresample/swresample.h"
    #include "libswscale/swscale.h"
};

class DecodeToYUV420P
{
public:
    DecodeToYUV420P();
    ~DecodeToYUV420P();
    int openVideo(QString video_path);
    int findVideoStream();
    int openDecode();
    void prepareData();
    void decodeYUV420P();
    void setOutputDir(const QString &dir);

private:
    AVFormatContext * pFormatContext;
    AVCodecContext * pCodeContext;
    const AVCodec *decoder;
    int videoIndex;
    AVPacket *pkt;
    AVFrame *picture;
    AVFrame *yuvPicture;
    SwsContext *yuvpSWscontext;
    QImage img;
    uint8_t *yuvbuffer;
    EncodeToH264 *toH264;
    QString outputDir;
};

#endif //YUV420P解码器
