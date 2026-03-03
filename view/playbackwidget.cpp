#pragma execution_character_set("utf-8")

#include "playbackwidget.h"

#include "model/database_manager.h"

#include <QButtonGroup>
#include <QCoreApplication>
#include <QDate>
#include <QDateEdit>
#include <QFileInfo>
#include <QGridLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QPixmap>
#include <QSlider>
#include <QSizePolicy>
#include <QScreen>
#include <QToolButton>
#include <QVBoxLayout>
#include <QDateTime>
#include <QDir>
#include <QThread>
#include <QTimer>
#include <QDebug>

#include "model/ffmpeg_player.h"

extern "C"
{
    #include "libavcodec/avcodec.h"
    #include "libavformat/avformat.h"
    #include "libavutil/imgutils.h"
    #include "libavutil/pixdesc.h"
    #include "libswscale/swscale.h"
}

namespace {
QString resolveUiAsset(const QString &fileName)
{
    QDir appDir(QCoreApplication::applicationDirPath());
    const QStringList roots = {
        appDir.filePath("img"),
        appDir.filePath("../../body-worn/img"),
        appDir.filePath("../img")
    };
    for (const QString &root : roots) {
        QFileInfo info(QDir(root).filePath(fileName));
        if (info.exists()) {
            return info.absoluteFilePath();
        }
    }
    return QString();
}

QString ffmpegError(int err)
{
    char buf[256];
    av_strerror(err, buf, sizeof(buf));
    return QString::fromLocal8Bit(buf);
}

QImage decodeFirstFrame(const QString &filePath)
{
    AVFormatContext *formatContext = nullptr;
    int openRes = avformat_open_input(&formatContext, filePath.toUtf8().constData(), nullptr, nullptr);
    if (openRes < 0) {
        qWarning() << "打开视频失败:" << filePath << ffmpegError(openRes);
        return QImage();
    }

    int infoRes = avformat_find_stream_info(formatContext, nullptr);
    if (infoRes < 0) {
        qWarning() << "读取视频信息失败:" << filePath << ffmpegError(infoRes);
        avformat_close_input(&formatContext);
        return QImage();
    }

    int videoIndex = -1;
    for (unsigned int i = 0; i < formatContext->nb_streams; ++i) {
        if (formatContext->streams[i]->codecpar->codec_type == AVMEDIA_TYPE_VIDEO) {
            videoIndex = static_cast<int>(i);
            break;
        }
    }
    if (videoIndex == -1) {
        avformat_close_input(&formatContext);
        return QImage();
    }

    AVCodecParameters *codecpar = formatContext->streams[videoIndex]->codecpar;
    const AVCodec *decoder = avcodec_find_decoder(codecpar->codec_id);
    if (!decoder) {
        avformat_close_input(&formatContext);
        return QImage();
    }

    AVCodecContext *codecContext = avcodec_alloc_context3(decoder);
    if (!codecContext) {
        avformat_close_input(&formatContext);
        return QImage();
    }

    int paramRes = avcodec_parameters_to_context(codecContext, codecpar);
    if (paramRes < 0) {
        avcodec_free_context(&codecContext);
        avformat_close_input(&formatContext);
        return QImage();
    }

    int openDecRes = avcodec_open2(codecContext, decoder, nullptr);
    if (openDecRes < 0) {
        avcodec_free_context(&codecContext);
        avformat_close_input(&formatContext);
        return QImage();
    }

    AVPacket *packet = av_packet_alloc();
    AVFrame *frame = av_frame_alloc();
    QImage result;

    SwsContext *swsCtx = nullptr;
    uint8_t *rgbData[4] = {nullptr, nullptr, nullptr, nullptr};
    int rgbLinesize[4] = {0, 0, 0, 0};

    while (av_read_frame(formatContext, packet) == 0) {
        if (packet->stream_index != videoIndex) {
            av_packet_unref(packet);
            continue;
        }

        if (avcodec_send_packet(codecContext, packet) != 0) {
            av_packet_unref(packet);
            continue;
        }

        while (true) {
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

            swsCtx = sws_getContext(srcW, srcH, srcFmt,
                                    srcW, srcH, AV_PIX_FMT_RGB24,
                                    SWS_BICUBIC, nullptr, nullptr, nullptr);
            if (!swsCtx) {
                break;
            }

            if (av_image_alloc(rgbData, rgbLinesize, srcW, srcH, AV_PIX_FMT_RGB24, 1) < 0) {
                break;
            }

            sws_scale(swsCtx, frame->data, frame->linesize, 0, srcH, rgbData, rgbLinesize);
            QImage image(rgbData[0], srcW, srcH, rgbLinesize[0], QImage::Format_RGB888);
            result = image.copy();
            break;
        }

        av_packet_unref(packet);
        if (!result.isNull()) {
            break;
        }
    }

    if (swsCtx) {
        sws_freeContext(swsCtx);
    }
    if (rgbData[0]) {
        av_freep(&rgbData[0]);
    }
    av_frame_free(&frame);
    av_packet_free(&packet);
    avcodec_free_context(&codecContext);
    avformat_close_input(&formatContext);

    return result;
}
}

PlaybackItemButton::PlaybackItemButton(int index, QWidget *parent)
    : QToolButton(parent)
    , m_index(index)
{
}

void PlaybackItemButton::mouseDoubleClickEvent(QMouseEvent *event)
{
    emit doubleClicked(m_index);
    QToolButton::mouseDoubleClickEvent(event);
}

PlaybackPlayerWidget::PlaybackPlayerWidget(const QList<QString> &paths, int index, int userId, QWidget *parent)
    : QWidget(parent)
    , m_title(new QLabel("录像播放", this))
    , m_fileLabel(new QLabel(this))
    , m_statusLabel(new QLabel("加载中...", this))
    , m_back(new QPushButton("返回", this))
    , m_play(new QPushButton("播放", this))
    , m_prev(new QPushButton("上一个", this))
    , m_next(new QPushButton("下一个", this))
    , m_capture(new QPushButton("截图", this))
    , m_speed1(new QPushButton("x1", this))
    , m_speed15(new QPushButton("x1.5", this))
    , m_speed2(new QPushButton("x2", this))
    , m_timeLabel(new QLabel("00:00 / 00:00", this))
    , m_progress(new QSlider(Qt::Horizontal, this))
    , m_player(new FfmpegPlayer())
    , m_video(new QLabel(this))
    , m_paths(paths)
    , m_index(index)
    , m_sliderPressed(false)
    , m_userId(userId)
    , m_playerThread(new QThread(this))
{
    setWindowTitle("录像播放");
    resize(980, 660);

    m_title->setObjectName("pageTitle");
    auto *subtitle = new QLabel("视频播放控制", this);
    subtitle->setObjectName("pageSubtitle");

    m_fileLabel->setAlignment(Qt::AlignCenter);
    m_fileLabel->setObjectName("fileLabel");
    m_statusLabel->setAlignment(Qt::AlignCenter);
    m_statusLabel->setObjectName("statusLabel");

    m_video->setObjectName("videoPanel");
    m_video->setAlignment(Qt::AlignCenter);
    m_video->setMinimumSize(720, 400);
    m_video->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    m_progress->setRange(0, 0);
    m_progress->setSingleStep(1000);
    m_progress->setPageStep(5000);

    m_speed1->setCheckable(true);
    m_speed15->setCheckable(true);
    m_speed2->setCheckable(true);
    m_speed1->setChecked(true);

    m_prev->setObjectName("ghostButton");
    m_next->setObjectName("ghostButton");
    m_capture->setObjectName("ghostButton");
    m_play->setObjectName("primaryButton");

    QFont buttonFont = m_play->font();
    buttonFont.setPointSize(11);
    m_play->setFont(buttonFont);
    m_prev->setFont(buttonFont);
    m_next->setFont(buttonFont);
    m_capture->setFont(buttonFont);
    m_speed1->setFont(buttonFont);
    m_speed15->setFont(buttonFont);
    m_speed2->setFont(buttonFont);

    m_player->moveToThread(m_playerThread);
    connect(m_playerThread, &QThread::started, m_player, &FfmpegPlayer::start);
    connect(m_player, &FfmpegPlayer::frameReady, this, [this](const QImage &image) {
        updateVideoFrame(image);
        if (!m_statusLabel->text().isEmpty()) {
            m_statusLabel->setText("");
        }
    });
    connect(m_player, &FfmpegPlayer::durationChanged, this, [this](qint64 duration) {
        m_progress->setMaximum(static_cast<int>(duration));
        updateTimeLabel(0, duration);
    });
    connect(m_player, &FfmpegPlayer::positionChanged, this, [this](qint64 position) {
        if (!m_sliderPressed) {
            m_progress->setValue(static_cast<int>(position));
        }
        updateTimeLabel(position, m_progress->maximum());
    });
    connect(m_player, &FfmpegPlayer::playbackFinished, this, [this]() {
        m_play->setText("播放");
    });
    connect(m_player, &FfmpegPlayer::errorOccurred, this, [this](const QString &message) {
        m_statusLabel->setText(message);
        DatabaseManager::instance().addOperationLog(m_userId, "回放失败", message);
    });

    playAt(m_index);

    auto *headerBar = new QWidget(this);
    headerBar->setObjectName("pageHeader");
    auto *header = new QHBoxLayout(headerBar);
    header->setContentsMargins(16, 10, 16, 10);
    header->setSpacing(12);
    auto *accent = new QLabel(headerBar);
    accent->setObjectName("headerAccent");
    accent->setFixedSize(6, 28);
    header->addWidget(accent);
    auto *headerIcon = new QLabel(headerBar);
    headerIcon->setObjectName("headerIcon");
    headerIcon->setFixedSize(34, 34);
    const QString headerIconPath = resolveUiAsset("回放.png");
    if (!headerIconPath.isEmpty()) {
        headerIcon->setPixmap(QPixmap(headerIconPath).scaled(22, 22, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    }
    header->addWidget(headerIcon);
    auto *titleStack = new QVBoxLayout();
    titleStack->setSpacing(2);
    titleStack->addWidget(m_title);
    titleStack->addWidget(subtitle);
    header->addLayout(titleStack);
    header->addStretch(1);
    m_back->setObjectName("ghostButton");
    header->addWidget(m_back);

    auto *progressRow = new QHBoxLayout();
    progressRow->addWidget(m_progress, 1);
    progressRow->addSpacing(10);
    progressRow->addWidget(m_timeLabel);

    auto *controlRow = new QHBoxLayout();
    controlRow->addWidget(m_prev);
    controlRow->addSpacing(8);
    controlRow->addWidget(m_play);
    controlRow->addSpacing(8);
    controlRow->addWidget(m_next);
    controlRow->addSpacing(16);
    controlRow->addWidget(m_capture);
    controlRow->addStretch(1);
    controlRow->addWidget(new QLabel("倍速：", this));
    controlRow->addSpacing(6);
    controlRow->addWidget(m_speed1);
    controlRow->addWidget(m_speed15);
    controlRow->addWidget(m_speed2);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(20, 16, 20, 16);
    layout->setSpacing(12);
    layout->addWidget(headerBar);
    layout->addWidget(m_fileLabel);
    layout->addWidget(m_video, 1);
    layout->addWidget(m_statusLabel);
    layout->addLayout(progressRow);
    layout->addLayout(controlRow);

    connect(m_back, &QPushButton::clicked, this, [this]() {
        if (m_player) {
            m_player->stop();
        }
        if (m_playerThread->isRunning()) {
            m_playerThread->quit();
            m_playerThread->wait();
        }
        emit backClicked();
        close();
    });

    connect(m_play, &QPushButton::clicked, this, [this]() {
        if (m_play->text() == "暂停") {
            m_player->pause(true);
            m_play->setText("播放");
            qDebug() << "回放暂停:" << m_sourcePath;
        } else {
            m_player->pause(false);
            m_play->setText("暂停");
            qDebug() << "回放继续:" << m_sourcePath;
        }
    });

    connect(m_prev, &QPushButton::clicked, this, [this]() {
        if (m_index > 0) {
            playAt(m_index - 1);
        }
    });

    connect(m_next, &QPushButton::clicked, this, [this]() {
        if (m_index + 1 < m_paths.size()) {
            playAt(m_index + 1);
        }
    });

    connect(m_capture, &QPushButton::clicked, this, [this]() {
        QPixmap pix;
        if (!m_lastFrame.isNull()) {
            pix = QPixmap::fromImage(m_lastFrame);
        } else if (QScreen *screen = QGuiApplication::primaryScreen()) {
            pix = screen->grabWindow(m_video->winId());
        }
        if (pix.isNull()) {
            QMessageBox::warning(this, "提示", "截图失败，请稍后重试");
            DatabaseManager::instance().addOperationLog(m_userId, "回放截图失败", "");
            return;
        }
        const QString dirPath = resolveCaptureDir();
        QDir dir(dirPath);
        if (!dir.exists()) {
            dir.mkpath(".");
        }
        const QString name = QString("capture_%1.png").arg(QDateTime::currentDateTime().toString("yyyyMMddhhmmss"));
        const QString filePath = dir.filePath(name);
        if (!pix.save(filePath)) {
            QMessageBox::warning(this, "提示", "截图保存失败");
            DatabaseManager::instance().addOperationLog(m_userId, "回放截图保存失败", filePath);
            return;
        }
        const QString date = QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss");
        if (!DatabaseManager::instance().addSourceRecord(m_userId, date, "photo", filePath)) {
            QMessageBox::warning(this, "提示", "截图已保存，但写入数据库失败");
            DatabaseManager::instance().addOperationLog(m_userId, "回放截图写入失败", filePath);
            return;
        }
        QMessageBox::information(this, "提示", QString("截图成功：%1").arg(filePath));
        DatabaseManager::instance().addOperationLog(m_userId, "回放截图成功", filePath);
        qDebug() << "回放截图成功:" << filePath;
    });

    connect(m_speed1, &QPushButton::clicked, this, [this]() {
        m_speed1->setChecked(true);
        m_speed15->setChecked(false);
        m_speed2->setChecked(false);
        m_player->setPlaybackRate(1.0);
        qDebug() << "回放倍速: x1";
    });
    connect(m_speed15, &QPushButton::clicked, this, [this]() {
        m_speed1->setChecked(false);
        m_speed15->setChecked(true);
        m_speed2->setChecked(false);
        m_player->setPlaybackRate(1.5);
        qDebug() << "回放倍速: x1.5";
    });
    connect(m_speed2, &QPushButton::clicked, this, [this]() {
        m_speed1->setChecked(false);
        m_speed15->setChecked(false);
        m_speed2->setChecked(true);
        m_player->setPlaybackRate(2.0);
        qDebug() << "回放倍速: x2";
    });

    connect(m_progress, &QSlider::sliderPressed, this, [this]() {
        m_sliderPressed = true;
    });
    connect(m_progress, &QSlider::sliderReleased, this, [this]() {
        m_sliderPressed = false;
        m_player->seekTo(m_progress->value());
    });
    connect(m_progress, &QSlider::sliderMoved, this, [this](int value) {
        updateTimeLabel(value, m_progress->maximum());
    });
}

PlaybackPlayerWidget::~PlaybackPlayerWidget()
{
    if (m_player) {
        m_player->stop();
    }
    if (m_playerThread && m_playerThread->isRunning()) {
        m_playerThread->quit();
        m_playerThread->wait();
    }
}

void PlaybackPlayerWidget::playAt(int index)
{
    if (index < 0 || index >= m_paths.size()) {
        return;
    }
    const QString filePath = m_paths.at(index);
    if (!QFileInfo::exists(filePath)) {
        QMessageBox::warning(this, "提示", "视频文件不存在或已被删除");
        return;
    }

    if (m_playerThread->isRunning()) {
        m_player->stop();
        m_playerThread->quit();
        m_playerThread->wait();
    }

    m_index = index;
    m_sourcePath = filePath;
    m_fileLabel->setText(QFileInfo(filePath).fileName());
    m_statusLabel->setText("加载中...");
    m_lastFrame = QImage();

    m_player->setFile(filePath);
    m_playerThread->start();
    m_play->setText("暂停");
    qDebug() << "开始回放:" << filePath;

    m_prev->setEnabled(m_index > 0);
    m_next->setEnabled(m_index + 1 < m_paths.size());
}

void PlaybackPlayerWidget::updateTimeLabel(qint64 position, qint64 duration)
{
    const auto fmtTime = [](qint64 ms) -> QString {
        if (ms < 0) {
            ms = 0;
        }
        const qint64 secs = ms / 1000;
        const qint64 h = secs / 3600;
        const qint64 m = (secs % 3600) / 60;
        const qint64 s = secs % 60;
        if (h > 0) {
            return QString("%1:%2:%3")
                .arg(h, 2, 10, QLatin1Char('0'))
                .arg(m, 2, 10, QLatin1Char('0'))
                .arg(s, 2, 10, QLatin1Char('0'));
        }
        return QString("%1:%2")
            .arg(m, 2, 10, QLatin1Char('0'))
            .arg(s, 2, 10, QLatin1Char('0'));
    };

    m_timeLabel->setText(QString("%1 / %2").arg(fmtTime(position), fmtTime(duration)));
}

QString PlaybackPlayerWidget::resolveCaptureDir() const
{
    QString latestDeviceId;
    if (DatabaseManager::instance().loadLatestDeviceId(latestDeviceId)) {
        QString videoPath;
        QString photoPath;
        if (DatabaseManager::instance().loadSettingsPaths(latestDeviceId, videoPath, photoPath)) {
            if (!photoPath.trimmed().isEmpty()) {
                return photoPath;
            }
        }
    }
    return QDir::currentPath();
}

void PlaybackPlayerWidget::updateVideoFrame(const QImage &image)
{
    if (image.isNull()) {
        return;
    }
    m_lastFrame = image;
    QPixmap pixmap = QPixmap::fromImage(image);
    m_video->setPixmap(pixmap.scaled(m_video->size(), Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation));
}

void PlaybackPlayerWidget::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    if (!m_lastFrame.isNull()) {
        updateVideoFrame(m_lastFrame);
    }
}

PlaybackWidget::PlaybackWidget(QWidget *parent)
    : QWidget(parent)
    , m_title(new QLabel("录像回放", this))
    , m_subTitle(new QLabel("录像检索与回放", this))
    , m_emptyHint(new QLabel("该日期暂无录像", this))
    , m_dateEdit(new QDateEdit(this))
    , m_listPanel(new QWidget(this))
    , m_grid(new QGridLayout())
    , m_group(new QButtonGroup(this))
    , m_prev(new QPushButton("上一页", this))
    , m_next(new QPushButton("下一页", this))
    , m_pageLabel(new QLabel("0 / 0", this))
    , m_confirm(new QPushButton("确定", this))
    , m_back(new QPushButton("返回", this))
    , m_page(0)
    , m_pageSize(6)
    , m_selectedIndex(-1)
    , m_userId(-1)
{
    setWindowTitle("录像回放");
    resize(980, 680);

    m_title->setObjectName("pageTitle");
    m_subTitle->setObjectName("pageSubtitle");

    m_emptyHint->setAlignment(Qt::AlignCenter);
    m_emptyHint->setObjectName("emptyHint");

    m_dateEdit->setCalendarPopup(true);
    m_dateEdit->setDisplayFormat("yyyy-MM-dd");

    auto *headerBar = new QWidget(this);
    headerBar->setObjectName("pageHeader");
    auto *header = new QHBoxLayout(headerBar);
    header->setContentsMargins(16, 10, 16, 10);
    header->setSpacing(12);
    auto *accent = new QLabel(headerBar);
    accent->setObjectName("headerAccent");
    accent->setFixedSize(6, 28);
    header->addWidget(accent);
    auto *headerIcon = new QLabel(headerBar);
    headerIcon->setObjectName("headerIcon");
    headerIcon->setFixedSize(34, 34);
    const QString headerIconPath = resolveUiAsset("回放.png");
    if (!headerIconPath.isEmpty()) {
        headerIcon->setPixmap(QPixmap(headerIconPath).scaled(22, 22, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    }
    header->addWidget(headerIcon);
    auto *titleStack = new QVBoxLayout();
    titleStack->setSpacing(2);
    titleStack->addWidget(m_title);
    titleStack->addWidget(m_subTitle);
    header->addLayout(titleStack);
    header->addStretch(1);
    header->addWidget(new QLabel("日期：", this));
    header->addWidget(m_dateEdit);

    m_grid->setHorizontalSpacing(18);
    m_grid->setVerticalSpacing(18);
    m_grid->setContentsMargins(14, 14, 14, 14);
    m_listPanel->setLayout(m_grid);
    m_listPanel->setObjectName("listPanel");

    auto *pageRow = new QHBoxLayout();
    pageRow->addStretch(1);
    pageRow->addWidget(m_prev);
    pageRow->addSpacing(10);
    pageRow->addWidget(m_pageLabel);
    pageRow->addSpacing(10);
    pageRow->addWidget(m_next);
    pageRow->addStretch(1);

    auto *bottomRow = new QHBoxLayout();
    bottomRow->addStretch(1);
    bottomRow->addWidget(m_confirm);
    bottomRow->addSpacing(20);
    bottomRow->addWidget(m_back);
    bottomRow->addStretch(1);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(24, 20, 24, 20);
    layout->setSpacing(16);
    layout->addWidget(headerBar);
    layout->addWidget(m_listPanel, 1);
    layout->addWidget(m_emptyHint);
    layout->addLayout(pageRow);
    layout->addLayout(bottomRow);

    m_prev->setFixedSize(110, 38);
    m_next->setFixedSize(110, 38);
    m_confirm->setFixedSize(168, 48);
    m_back->setFixedSize(168, 48);
    m_pageLabel->setAlignment(Qt::AlignCenter);
    m_pageLabel->setMinimumWidth(72);
    m_pageLabel->setObjectName("pageLabel");

    QFont pageFont = m_prev->font();
    pageFont.setPointSize(10);
    m_prev->setFont(pageFont);
    m_next->setFont(pageFont);
    m_pageLabel->setFont(pageFont);

    QFont actionFont = m_confirm->font();
    actionFont.setPointSize(12);
    actionFont.setBold(true);
    m_confirm->setFont(actionFont);
    m_back->setFont(actionFont);

    m_prev->setObjectName("pageButton");
    m_next->setObjectName("pageButton");
    m_confirm->setObjectName("primaryButton");
    m_back->setObjectName("ghostButton");

    m_group->setExclusive(true);

    connect(m_back, &QPushButton::clicked, this, &PlaybackWidget::backClicked);
    connect(m_prev, &QPushButton::clicked, this, [this]() {
        if (m_page > 0) {
            m_page--;
            m_selectedIndex = -1;
            refreshPage();
        }
    });
    connect(m_next, &QPushButton::clicked, this, [this]() {
        const int totalPages = m_records.isEmpty() ? 0 : (m_records.size() + m_pageSize - 1) / m_pageSize;
        if (m_page + 1 < totalPages) {
            m_page++;
            m_selectedIndex = -1;
            refreshPage();
        }
    });
    connect(m_confirm, &QPushButton::clicked, this, [this]() {
        if (m_selectedIndex < 0 || m_selectedIndex >= m_records.size()) {
            QMessageBox::information(this, "提示", "请先选择要回放的视频");
            return;
        }
        openPlayer(m_selectedIndex);
    });
    connect(m_dateEdit, &QDateEdit::dateChanged, this, [this](const QDate &date) {
        reloadForDate(date);
    });

    QString latestDate;
    if (DatabaseManager::instance().loadLatestVideoDate(latestDate)) {
        const QDate date = QDate::fromString(latestDate.left(10), "yyyy-MM-dd");
        if (date.isValid()) {
            m_dateEdit->setDate(date);
        } else {
            m_dateEdit->setDate(QDate::currentDate());
        }
    } else {
        m_dateEdit->setDate(QDate::currentDate());
    }

    reloadForDate(m_dateEdit->date());
    qDebug() << "进入录像回放界面";
}

void PlaybackWidget::setCurrentUserId(int userId)
{
    m_userId = userId;
}

void PlaybackWidget::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    // 进入回放界面时刷新一次，并延迟再刷新以等待录制结束写入
    reloadForDate(m_dateEdit->date());
    QTimer::singleShot(800, this, [this]() {
        reloadForDate(m_dateEdit->date());
    });
}

void PlaybackWidget::reloadForDate(const QDate &date)
{
    QList<DatabaseManager::SourceRecord> records;
    if (!DatabaseManager::instance().loadVideoSourcesByDate(date.toString("yyyy-MM-dd"), records)) {
        qWarning() << "读取录像列表失败，日期:" << date.toString("yyyy-MM-dd");
    }

    m_thumbCache.clear();
    m_records.clear();
    for (const auto &record : records) {
        if (record.state != 1) {
            continue;
        }
        PlaybackItem item;
        item.date = record.date;
        item.path = record.path;
        m_records.push_back(item);
    }

    m_page = 0;
    m_selectedIndex = -1;
    refreshPage();
    qDebug() << "加载录像日期:" << date.toString("yyyy-MM-dd") << "count:" << m_records.size();
}

void PlaybackWidget::refreshPage()
{
    clearGrid();

    const int totalCount = m_records.size();
    const int totalPages = totalCount == 0 ? 0 : (totalCount + m_pageSize - 1) / m_pageSize;
    if (totalPages == 0) {
        m_pageLabel->setText("0 / 0");
    } else {
        m_pageLabel->setText(QString("%1 / %2").arg(m_page + 1).arg(totalPages));
    }

    m_emptyHint->setVisible(totalCount == 0);
    m_listPanel->setVisible(totalCount > 0);
    m_confirm->setEnabled(totalCount > 0);

    if (totalCount == 0) {
        return;
    }

    const int start = m_page * m_pageSize;
    const int end = qMin(start + m_pageSize, totalCount);

    int row = 0;
    int col = 0;
    for (int i = start; i < end; ++i) {
        const auto &item = m_records.at(i);
        auto *btn = new PlaybackItemButton(i, m_listPanel);
        btn->setCheckable(true);
        btn->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
        btn->setIconSize(QSize(220, 124));
        btn->setMinimumSize(260, 190);

        QPixmap thumb = buildThumbnail(item.path);
        btn->setIcon(QIcon(thumb));

        const QString name = QFileInfo(item.path).fileName();
        QString timeText = item.date.mid(11, 8);
        if (timeText.trimmed().isEmpty()) {
            timeText = "--:--:--";
        }
        btn->setText(QString("%1\n%2").arg(name, timeText));

        connect(btn, &QToolButton::clicked, this, [this, i]() {
            m_selectedIndex = i;
        });
        connect(btn, &PlaybackItemButton::doubleClicked, this, [this](int index) {
            m_selectedIndex = index;
            openPlayer(index);
        });

        m_group->addButton(btn);
        m_grid->addWidget(btn, row, col);

        col++;
        if (col >= 2) {
            col = 0;
            row++;
        }
    }
}

void PlaybackWidget::clearGrid()
{
    while (auto *item = m_grid->takeAt(0)) {
        if (item->widget()) {
            item->widget()->deleteLater();
        }
        delete item;
    }

    const auto buttons = m_group->buttons();
    for (auto *button : buttons) {
        m_group->removeButton(button);
    }
}

QPixmap PlaybackWidget::buildThumbnail(const QString &filePath)
{
    if (m_thumbCache.contains(filePath)) {
        return m_thumbCache.value(filePath);
    }

    QImage image = decodeFirstFrame(filePath);
    if (image.isNull()) {
        QPixmap placeholder(220, 124);
        placeholder.fill(QColor("#e2e8f0"));
        QPainter painter(&placeholder);
        painter.setPen(QColor("#64748b"));
        painter.drawText(placeholder.rect(), Qt::AlignCenter, "无预览");
        painter.end();
        m_thumbCache.insert(filePath, placeholder);
        return placeholder;
    }

    QPixmap pixmap = QPixmap::fromImage(image.scaled(220, 124, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation));
    m_thumbCache.insert(filePath, pixmap);
    return pixmap;
}

void PlaybackWidget::openPlayer(int index)
{
    if (index < 0 || index >= m_records.size()) {
        QMessageBox::information(this, "提示", "请先选择要回放的视频");
        return;
    }

    const QString currentPath = m_records.at(index).path;
    if (!QFileInfo::exists(currentPath)) {
        QMessageBox::warning(this, "提示", "视频文件不存在或已被删除");
        return;
    }

    DatabaseManager::instance().addOperationLog(m_userId, "开始回放", currentPath);
    qDebug() << "打开回放播放器:" << currentPath;

    QList<QString> paths;
    paths.reserve(m_records.size());
    for (const auto &item : m_records) {
        paths.push_back(item.path);
    }

    auto *player = new PlaybackPlayerWidget(paths, index, m_userId);
    player->setAttribute(Qt::WA_DeleteOnClose);
    connect(player, &PlaybackPlayerWidget::backClicked, this, [this]() {
        this->show();
    });
    this->hide();
    player->show();
}
