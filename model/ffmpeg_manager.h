#ifndef FFMPEG_MANAGER_H
#define FFMPEG_MANAGER_H

#include <QString>

class FfmpegManager
{
public:
    static FfmpegManager &instance();

    void setPreferredCameraName(const QString &name);
    QString preferredCameraName() const;

    bool transcode(const QString &sourcePath, const QString &destPath);
    bool decodeToRgb32(const QString &sourcePath);
    bool decodeToYuv420pToH264(const QString &sourcePath, const QString &outputDir);
    QString cameraDeviceName() const;
    QString ffmpegExecutablePath() const;

private:
    FfmpegManager() = default;
    ~FfmpegManager() = default;
    FfmpegManager(const FfmpegManager &) = delete;
    FfmpegManager &operator=(const FfmpegManager &) = delete;

    QString m_preferredCameraName;
};

#endif //ffmpeg管理器
