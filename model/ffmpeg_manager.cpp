#include "ffmpeg_manager.h"

#include "decodetorgb32.h"
#include "decodetoyuv420p.h"
#include "trancecode.h"
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QDebug>
#include <QProcess>

extern "C"
{
    #include "libavdevice/avdevice.h"
    #include "libavformat/avformat.h"
};

FfmpegManager &FfmpegManager::instance()
{
    static FfmpegManager inst;
    return inst;
}

void FfmpegManager::setPreferredCameraName(const QString &name)
{
    m_preferredCameraName = name.trimmed();
}

QString FfmpegManager::preferredCameraName() const
{
    return m_preferredCameraName;
}

bool FfmpegManager::transcode(const QString &sourcePath, const QString &destPath)
{
    if (sourcePath.isEmpty() || destPath.isEmpty()) {
        qWarning() << "transcode path empty";
        return false;
    }
    if (!QFileInfo::exists(sourcePath)) {
        qWarning() << "source not found:" << sourcePath;
        return false;
    }

    qDebug() << "开始转码:" << sourcePath << "->" << destPath;
    TranceCode tc(sourcePath, destPath);
    if (!tc.initDecode()) {
        qWarning() << "转码解封装失败";
        return false;
    }
    if (!tc.initEncode()) {
        qWarning() << "转码封装初始化失败";
        return false;
    }
    if (!tc.trance()) {
        qWarning() << "转码过程失败";
        return false;
    }
    qDebug() << "转码完成:" << destPath;
    return true;
}

bool FfmpegManager::decodeToRgb32(const QString &sourcePath)
{
    if (sourcePath.isEmpty() || !QFileInfo::exists(sourcePath)) {
        qWarning() << "source not found:" << sourcePath;
        return false;
    }

    DecodeToRGB32 decoder;
    if (decoder.openVideo(sourcePath) != 0) {
        return false;
    }
    if (decoder.findVideoStream() != 0) {
        return false;
    }
    if (decoder.openDecode() != 0) {
        return false;
    }
    decoder.prepareData();
    decoder.decodeRGB();
    return true;
}

bool FfmpegManager::decodeToYuv420pToH264(const QString &sourcePath, const QString &outputDir)
{
    if (sourcePath.isEmpty() || !QFileInfo::exists(sourcePath)) {
        qWarning() << "source not found:" << sourcePath;
        return false;
    }

    DecodeToYUV420P decoder;
    decoder.setOutputDir(outputDir);
    if (decoder.openVideo(sourcePath) != 0) {
        return false;
    }
    if (decoder.findVideoStream() != 0) {
        return false;
    }
    if (decoder.openDecode() != 0) {
        return false;
    }
    decoder.prepareData();
    decoder.decodeYUV420P();
    return true;
}

QString FfmpegManager::cameraDeviceName() const
{
    if (!m_preferredCameraName.isEmpty()) {
        return m_preferredCameraName;
    }
    // Return default camera name.
    return QStringLiteral("Integrated Camera");
}

QString FfmpegManager::ffmpegExecutablePath() const
{
    QDir appDir(QCoreApplication::applicationDirPath());
    const QStringList candidates = {
        appDir.filePath("ffmpeg.exe"),
        appDir.filePath("../ffmpeg-release-full-shared/bin/ffmpeg.exe"),
        appDir.filePath("../ffmpeg/bin/ffmpeg.exe"),
        appDir.filePath("../../ffmpeg-release-full-shared/bin/ffmpeg.exe"),
        appDir.filePath("../../ffmpeg/bin/ffmpeg.exe")
    };
    for (const QString &path : candidates) {
        if (QFileInfo::exists(path)) {
            return QFileInfo(path).absoluteFilePath();
        }
    }
    return QStringLiteral("ffmpeg");
}
