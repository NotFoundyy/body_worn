#ifndef TRANCECODE_H
#define TRANCECODE_H

#include <QString>
#include <QDebug>
#include <QImage>

extern "C"
{
    #include "libavcodec/avcodec.h"
    #include "libavdevice/avdevice.h"
    #include "libavfilter/avfilter.h"
    #include "libavformat/avformat.h"
    #include "libavutil/avutil.h"
    #include "libswresample/swresample.h"
    #include "libswscale/swscale.h"
};

class TranceCode
{
public:
    TranceCode(QString sourcePath, QString destPath);
    ~TranceCode();
    bool initDecode();
    bool initEncode();
    bool trance();

private:
    void cleanup();
    QString sourcePath;
    QString destPath;
    AVFormatContext *pFormatContext;
    AVFormatContext *destpFormatContext;
    const AVOutputFormat *oformat;
    int video_index;
    AVPacket *pkt;
    AVStream * newStream;
};

#endif //转码器
