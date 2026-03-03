#pragma execution_character_set("utf-8")

#include "transcodewidget.h"

#include "model/database_manager.h"
#include "model/ffmpeg_manager.h"

#include <QCoreApplication>
#include <QDateEdit>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QImage>
#include <QLabel>
#include <QMessageBox>
#include <QPixmap>
#include <QProgressBar>
#include <QScrollArea>
#include <QButtonGroup>
#include <QPushButton>
#include <QToolButton>
#include <QVBoxLayout>
#include <QComboBox>
#include <QLineEdit>
#include <QThread>
#include <QShowEvent>
#include <QDebug>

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
#include <QPainter>

TranscodeWorker::TranscodeWorker(const QString &src, const QString &dst)
    : m_src(src)
    , m_dst(dst)
{
}

void TranscodeWorker::run()
{
    //调用封装的转码逻辑
    const bool ok = FfmpegManager::instance().transcode(m_src, m_dst);
    emit finished(ok, ok ? QStringLiteral("转码完成") : QStringLiteral("转码失败"));
}

TranscodeWidget::TranscodeWidget(QWidget *parent)
    : QWidget(parent)
    , m_title(new QLabel("录像转码", this))
    , m_subTitle(new QLabel("格式转换与保存", this))
    , m_emptyHint(new QLabel("该日期暂无录像", this))
    , m_dateEdit(new QDateEdit(this))
    , m_scrollArea(new QScrollArea(this))
    , m_listPanel(new QWidget(this))
    , m_grid(new QGridLayout())
    , m_formatBox(new QComboBox(this))
    , m_outputPath(new QLineEdit(this))
    , m_browse(new QPushButton("+", this))
    , m_confirm(new QPushButton("确定", this))
    , m_back(new QPushButton("返回", this))
    , m_progress(new QProgressBar(this))
    , m_buttonGroup(new QButtonGroup(this))
    , m_selectedIndex(-1)
    , m_transcoding(false)
{
    setWindowTitle("录像转码");
    resize(980, 680);

    const auto resolveIcon = [](const QString &fileName) -> QString {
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
    };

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
    const QString headerIconPath = resolveIcon("录像.png");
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

    m_scrollArea->setWidgetResizable(true);
    m_scrollArea->setWidget(m_listPanel);
    m_scrollArea->setFrameShape(QFrame::NoFrame);

    m_formatBox->addItems(QStringList() << "mp4" << "flv" << "h264");

    m_outputPath->setPlaceholderText("选择转码保存路径");

    auto *optionRow = new QHBoxLayout();
    optionRow->addWidget(new QLabel("输出格式：", this));
    optionRow->addWidget(m_formatBox);
    optionRow->addSpacing(12);
    optionRow->addWidget(new QLabel("保存路径：", this));
    optionRow->addWidget(m_outputPath, 1);
    optionRow->addWidget(m_browse);

    auto *tipLabel = new QLabel("提示：当前为封装转码，源编码需兼容目标格式（如 H.264→MP4/FLV）。", this);
    tipLabel->setObjectName("tipLabel");

    m_progress->setRange(0, 100);
    m_progress->setValue(0);

    auto *bottomRow = new QHBoxLayout();
    bottomRow->addStretch(1);
    bottomRow->addWidget(m_confirm);
    bottomRow->addSpacing(16);
    bottomRow->addWidget(m_back);
    bottomRow->addStretch(1);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(24, 20, 24, 20);
    layout->setSpacing(16);
    layout->addWidget(headerBar);
    layout->addWidget(m_scrollArea, 1);
    layout->addWidget(m_emptyHint);
    layout->addLayout(optionRow);
    layout->addWidget(tipLabel);
    layout->addWidget(m_progress);
    layout->addLayout(bottomRow);

    m_confirm->setFixedSize(160, 44);
    m_back->setFixedSize(160, 44);
    m_browse->setFixedSize(42, 36);

    m_confirm->setObjectName("primaryButton");
    m_back->setObjectName("ghostButton");
    m_buttonGroup->setExclusive(true);

    connect(m_back, &QPushButton::clicked, this, &TranscodeWidget::backClicked);
    connect(m_browse, &QPushButton::clicked, this, [this]() {
        const QString dir = QFileDialog::getExistingDirectory(this, "选择转码保存路径");
        if (!dir.isEmpty()) {
            m_outputPath->setText(dir);
        }
    });
    connect(m_confirm, &QPushButton::clicked, this, [this]() {
        startTranscode();
    });
    connect(m_dateEdit, &QDateEdit::dateChanged, this, [this](const QDate &date) {
        reloadForDate(date);
    });
    connect(m_buttonGroup, QOverload<int>::of(&QButtonGroup::buttonClicked), this, [this](int id) {
        m_selectedIndex = id;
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
    qDebug() << "进入录像转码界面";
}

TranscodeWidget::~TranscodeWidget() = default;

void TranscodeWidget::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    QString latestDate;
    if (DatabaseManager::instance().loadLatestVideoDate(latestDate)) {
        const QDate date = QDate::fromString(latestDate.left(10), "yyyy-MM-dd");
        if (date.isValid()) {
            if (m_dateEdit->date() != date) {
                m_dateEdit->setDate(date);
            } else {
                reloadForDate(date);
            }
        }
    } else {
        reloadForDate(m_dateEdit->date());
    }
}

void TranscodeWidget::reloadForDate(const QDate &date)
{
    m_records.clear();
    m_thumbCache.clear();
    QList<DatabaseManager::SourceRecord> records;
    if (!DatabaseManager::instance().loadVideoSourcesByDate(date.toString("yyyy-MM-dd"), records)) {
        qWarning() << "读取录像列表失败，日期:" << date.toString("yyyy-MM-dd");
    }
    for (const auto &record : records) {
        if (record.state != 1) {
            qDebug() << "跳过录制中视频:" << record.path;
            continue;
        }
        VideoItem item;
        item.date = record.date;
        item.path = record.path;
        m_records.push_back(item);
    }
    m_selectedIndex = -1;
    refreshGrid();
    qDebug() << "加载转码列表日期:" << date.toString("yyyy-MM-dd") << "count:" << m_records.size();
}

QPixmap TranscodeWidget::buildThumbnail(const QString &filePath)
{
    if (m_thumbCache.contains(filePath)) {
        return m_thumbCache.value(filePath);
    }

    QPixmap pix;
    const QImage image = decodeFirstFrame(filePath);
    if (!image.isNull()) {
        pix = QPixmap::fromImage(image);
    }

    if (pix.isNull()) {
        QPixmap placeholder(220, 140);
        placeholder.fill(QColor("#e2e8f0"));
        QPainter painter(&placeholder);
        painter.setPen(QColor("#64748b"));
        painter.drawText(placeholder.rect(), Qt::AlignCenter, "无预览");
        painter.end();
        pix = placeholder;
    }

    m_thumbCache.insert(filePath, pix);
    return pix;
}

void TranscodeWidget::refreshGrid()
{
    const auto buttons = m_buttonGroup->buttons();
    for (auto *button : buttons) {
        m_buttonGroup->removeButton(button);
    }
    while (auto *item = m_grid->takeAt(0)) {
        if (item->widget()) {
            item->widget()->deleteLater();
        }
        delete item;
    }

    const int total = m_records.size();
    m_emptyHint->setVisible(total == 0);
    m_scrollArea->setVisible(total > 0);
    m_confirm->setEnabled(total > 0);

    int row = 0;
    int col = 0;
    for (int i = 0; i < total; ++i) {
        const auto &item = m_records.at(i);
        auto *btn = new QToolButton(m_listPanel);
        btn->setCheckable(true);
        btn->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
        btn->setIconSize(QSize(220, 140));
        btn->setMinimumSize(240, 190);
        btn->setAutoExclusive(true);
        m_buttonGroup->addButton(btn, i);

        const QPixmap pix = buildThumbnail(item.path);
        btn->setIcon(QIcon(pix.scaled(220, 140, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation)));

        const QString name = QFileInfo(item.path).fileName();
        QString timeText = item.date.mid(11, 8);
        if (timeText.trimmed().isEmpty()) {
            timeText = "--:--:--";
        }
        btn->setText(QString("%1\n%2").arg(name, timeText));

        m_grid->addWidget(btn, row, col);
        col++;
        if (col >= 3) {
            col = 0;
            row++;
        }
    }
}

void TranscodeWidget::startTranscode()
{
    if (m_transcoding) {
        QMessageBox::information(this, "提示", "正在转码中，请稍候");
        return;
    }
    if (m_selectedIndex < 0 || m_selectedIndex >= m_records.size()) {
        QMessageBox::information(this, "提示", "请先选择要转码的视频");
        return;
    }

    const QString srcPath = m_records.at(m_selectedIndex).path;
    if (!QFileInfo::exists(srcPath)) {
        QMessageBox::warning(this, "提示", "源文件不存在或已被删除");
        return;
    }

    const QString ext = m_formatBox->currentText();
    if (ext.isEmpty()) {
        QMessageBox::warning(this, "提示", "请选择转码格式");
        return;
    }

    const QString outputDir = m_outputPath->text().trimmed();
    if (outputDir.isEmpty()) {
        QMessageBox::warning(this, "提示", "请选择转码保存路径");
        return;
    }
    QDir outDir(outputDir);
    if (!outDir.exists()) {
        outDir.mkpath(".");
    }

    const QString destPath = buildOutputPath(srcPath, ext, outputDir);
    if (QFileInfo(srcPath).suffix().compare(ext, Qt::CaseInsensitive) == 0) {
        QMessageBox::information(this, "提示", "目标格式与原格式相同，无需转码");
        return;
    }

    qDebug() << "开始转码:" << srcPath << "->" << destPath;
    m_transcoding = true;
    m_progress->setRange(0, 0);
    m_progress->setValue(0);
    DatabaseManager::instance().addOperationLog(-1, "开始转码",
                                                QString("源：%1  目标：%2").arg(srcPath, destPath));

    auto *worker = new TranscodeWorker(srcPath, destPath);
    auto *thread = new QThread(this);
    worker->moveToThread(thread);

    connect(thread, &QThread::started, worker, &TranscodeWorker::run);
    connect(worker, &TranscodeWorker::finished, this, [this, thread, worker, srcPath, destPath](bool ok, const QString &message) {
        thread->quit();
        thread->wait();
        worker->deleteLater();
        thread->deleteLater();
        m_transcoding = false;
        m_progress->setRange(0, 100);
        m_progress->setValue(ok ? 100 : 0);
        DatabaseManager::instance().addOperationLog(-1, ok ? "转码成功" : "转码失败",
                                                    QString("源：%1  目标：%2").arg(srcPath, destPath));
        QMessageBox::information(this, "提示", ok ? "转码成功" : message);
        qDebug() << (ok ? "转码成功" : "转码失败") << ":" << destPath;
    });

    thread->start();
}

QString TranscodeWidget::buildOutputPath(const QString &srcPath, const QString &ext, const QString &outputDir) const
{
    QFileInfo info(srcPath);
    const QString base = info.completeBaseName();
    QDir dir(outputDir.isEmpty() ? info.dir().absolutePath() : outputDir);
    return dir.filePath(base + "." + ext);
}
