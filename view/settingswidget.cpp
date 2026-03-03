#include "settingswidget.h"

#include <QCoreApplication>
#include <QDir>
#include <QDebug>
#include <QFileInfo>
#include "model/database_manager.h"

#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QComboBox>
#include <QPixmap>
#include <QPushButton>
#include <QStorageInfo>
#include <QTimer>
#include <QCameraInfo>

SettingsWidget::SettingsWidget(QWidget *parent)
    : QWidget(parent)
    , m_status(new QLabel(this))
    , m_subStatus(new QLabel(this))
    , m_animTimer(new QTimer(this))
    , m_animStep(0)
    , m_checkToken(0)
    , m_deviceId(new QLineEdit(this))
    , m_storageTotal(new QLineEdit(this))
    , m_storageRemain(new QLineEdit(this))
    , m_videoPath(new QLineEdit(this))
    , m_photoPath(new QLineEdit(this))
    , m_cameraSelect(new QComboBox(this))
    , m_videoBrowse(new QPushButton("...", this))
    , m_photoBrowse(new QPushButton("...", this))
    , m_ok(new QPushButton("确定", this))
    , m_cancel(new QPushButton("取消", this))
{
    setWindowTitle("设置界面");
    resize(600, 700);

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

    constexpr int kLineEditHeight = 36;
    constexpr int kButtonHeight = 38;
    constexpr int kBrowseButtonWidth = 52;
    constexpr int kBrowseButtonHeight = 34;
    constexpr int kMainButtonWidth = 140;
    constexpr int kAnimIntervalMs = 200;

    //标题区
    auto *title = new QLabel("设置界面", this);
    auto *subtitle = new QLabel("设备参数设置", this);
    title->setObjectName("pageTitle");
    subtitle->setObjectName("pageSubtitle");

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
    const QString headerIconPath = resolveIcon("setting.png");
    if (!headerIconPath.isEmpty()) {
        headerIcon->setPixmap(QPixmap(headerIconPath).scaled(22, 22, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    }
    header->addWidget(headerIcon);
    auto *titleStack = new QVBoxLayout();
    titleStack->setSpacing(2);
    titleStack->addWidget(title);
    titleStack->addWidget(subtitle);
    header->addLayout(titleStack);
    header->addStretch(1);

    //表单布局
    auto *grid = new QGridLayout();
    grid->setHorizontalSpacing(18);
    grid->setVerticalSpacing(20);

    grid->addWidget(new QLabel("设备编号", this), 0, 0);
    grid->addWidget(m_deviceId, 0, 1, 1, 2);

    grid->addWidget(new QLabel("内存空间", this), 1, 0);
    grid->addWidget(m_storageTotal, 1, 1, 1, 2);

    grid->addWidget(new QLabel("内存剩余", this), 2, 0);
    grid->addWidget(m_storageRemain, 2, 1, 1, 2);

    grid->addWidget(new QLabel("录像存储", this), 3, 0);
    grid->addWidget(m_videoPath, 3, 1);
    grid->addWidget(m_videoBrowse, 3, 2);

    grid->addWidget(new QLabel("图片存储", this), 4, 0);
    grid->addWidget(m_photoPath, 4, 1);
    grid->addWidget(m_photoBrowse, 4, 2);

    grid->addWidget(new QLabel("摄 像 头", this), 5, 0);
    grid->addWidget(m_cameraSelect, 5, 1, 1, 2);

    m_status->setText("内存检测中");
    m_status->setAlignment(Qt::AlignCenter);
    m_subStatus->setText("");
    m_subStatus->setAlignment(Qt::AlignCenter);

    auto *buttonRow = new QHBoxLayout();
    buttonRow->addStretch(1);
    buttonRow->addWidget(m_ok);
    buttonRow->addSpacing(32);
    buttonRow->addWidget(m_cancel);
    buttonRow->addStretch(1);

    //主要布局
    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(60, 36, 60, 36);
    mainLayout->setSpacing(20);
    mainLayout->addWidget(headerBar);
    mainLayout->addLayout(grid);
    mainLayout->addWidget(m_status);
    mainLayout->addWidget(m_subStatus);
    mainLayout->addStretch(1);
    mainLayout->addLayout(buttonRow);

    m_videoBrowse->setFixedWidth(kBrowseButtonWidth);
    m_photoBrowse->setFixedWidth(kBrowseButtonWidth);
    m_videoBrowse->setFixedHeight(kBrowseButtonHeight);
    m_photoBrowse->setFixedHeight(kBrowseButtonHeight);
    m_ok->setFixedWidth(kMainButtonWidth);
    m_cancel->setFixedWidth(kMainButtonWidth);
    m_ok->setFixedHeight(kButtonHeight);
    m_cancel->setFixedHeight(kButtonHeight);
    m_ok->setObjectName("primaryButton");
    m_cancel->setObjectName("ghostButton");

    m_storageTotal->setReadOnly(true);
    m_storageRemain->setReadOnly(true);

    m_deviceId->setFixedHeight(kLineEditHeight);
    m_storageTotal->setFixedHeight(kLineEditHeight);
    m_storageRemain->setFixedHeight(kLineEditHeight);
    m_videoPath->setFixedHeight(kLineEditHeight);
    m_photoPath->setFixedHeight(kLineEditHeight);
    m_cameraSelect->setFixedHeight(kLineEditHeight);

    //重要操作打日志后再发信号
    connect(m_ok, &QPushButton::clicked, this, [this]() {
        qDebug() << "确认保存设置:" << deviceId() << videoPath() << photoPath();
        emit confirmClicked();
    });
    connect(m_cancel, &QPushButton::clicked, this, [this]() {
        qDebug() << "取消设置";
        emit cancelClicked();
    });
    connect(m_videoBrowse, &QPushButton::clicked, this, [this]() {
        qDebug() << "选择录像存储路径";
        emit browseVideoClicked();
    });
    connect(m_photoBrowse, &QPushButton::clicked, this, [this]() {
        qDebug() << "选择图片存储路径";
        emit browsePhotoClicked();
    });
    connect(m_deviceId, &QLineEdit::editingFinished, this, [this]() {
        //设备编号变更后自动匹配路径并刷新检测
        const QString id = m_deviceId->text().trimmed();
        qDebug() << "设备编号编辑完成:" << id;
        autoFillPaths(id);
        autoCheckStorage();
    });

    // 摄像头列表（仅用于设置界面选择）
    const auto cameras = QCameraInfo::availableCameras();
    if (cameras.isEmpty()) {
        m_cameraSelect->addItem("未检测到摄像头");
        m_cameraSelect->setEnabled(false);
    } else {
        for (const auto &info : cameras) {
            const QString desc = info.description().trimmed();
            const QString dev = info.deviceName().trimmed();
            const QString display = desc.isEmpty() ? dev : desc;
            m_cameraSelect->addItem(display, display);
        }
        QString preferred;
        if (DatabaseManager::instance().loadPreferredCameraName(preferred)) {
            const int idx = m_cameraSelect->findData(preferred);
            if (idx >= 0) {
                m_cameraSelect->setCurrentIndex(idx);
            }
        }
    }

    m_animTimer->setInterval(kAnimIntervalMs);
    connect(m_animTimer, &QTimer::timeout, this, [this]() {
        const int dots = (m_animStep % 4);
        m_animStep++;
        QString text = "内存检测中";
        for (int i = 0; i < dots; ++i) {
            text.append(".");
        }
        m_status->setText(text);
    });

    autoCheckStorage();
    qDebug() << "设置界面初始化完成";
}

QString SettingsWidget::deviceId() const { return m_deviceId->text().trimmed(); }
QString SettingsWidget::storageTotal() const { return m_storageTotal->text().trimmed(); }
QString SettingsWidget::storageRemain() const { return m_storageRemain->text().trimmed(); }
QString SettingsWidget::videoPath() const { return m_videoPath->text().trimmed(); }
QString SettingsWidget::photoPath() const { return m_photoPath->text().trimmed(); }
QString SettingsWidget::selectedCameraName() const
{
    if (!m_cameraSelect->isEnabled()) {
        return QString();
    }
    const QString data = m_cameraSelect->currentData().toString().trimmed();
    return data.isEmpty() ? m_cameraSelect->currentText().trimmed() : data;
}

void SettingsWidget::setStatusText(const QString &text)
{
    m_status->setText(text);
}

void SettingsWidget::setVideoPath(const QString &path)
{
    m_videoPath->setText(path);
    qDebug() << "录像存储路径设置为:" << path;
}

void SettingsWidget::setPhotoPath(const QString &path)
{
    m_photoPath->setText(path);
    qDebug() << "图片存储路径设置为:" << path;
}

void SettingsWidget::clearStoragePaths()
{
    m_videoPath->clear();
    m_photoPath->clear();
    qDebug() << "清空存储路径";
}

void SettingsWidget::autoCheckStorage(const QString &pathHint)
{
    //启动存储检测动画
    startCheckAnimation();
    m_subStatus->setText("");

    const int token = ++m_checkToken;
    const QString basePath = pathHint.isEmpty() ? QStorageInfo::root().rootPath() : pathHint;
    qDebug() << "开始检测存储:" << basePath;
    QStorageInfo storage(basePath);
    if (!storage.isValid() || !storage.isReady()) {
        m_storageTotal->setText("");
        m_storageRemain->setText("");
        stopCheckAnimation("内存检测失败");
        qWarning() << "存储检测失败:" << basePath;
        return;
    }

    const double gb = 1024.0 * 1024.0 * 1024.0;
    const double totalGb = storage.bytesTotal() / gb;
    const double freeGb = storage.bytesAvailable() / gb;
    m_storageTotal->setText(QString::number(totalGb, 'f', 1) + "G");
    m_storageRemain->setText(QString::number(freeGb, 'f', 1) + "G");
    qDebug() << "存储检测完成:" << basePath << "total" << totalGb << "GB"
             << "free" << freeGb << "GB";

    QTimer::singleShot(3000, this, [this, token]() {
        if (token != m_checkToken) {
            return;
        }
        stopCheckAnimation("内存检测完成");
    });
}

void SettingsWidget::startCheckAnimation()
{
    m_animStep = 0;
    if (!m_animTimer->isActive()) {
        m_animTimer->start();
    }
}

void SettingsWidget::stopCheckAnimation(const QString &finalText)
{
    if (m_animTimer->isActive()) {
        m_animTimer->stop();
    }
    m_status->setText(finalText);
    m_subStatus->setText("");
}

void SettingsWidget::autoFillPaths(const QString &deviceId)
{
    if (deviceId.isEmpty()) {
        return;
    }
    QString video;
    QString photo;
    if (DatabaseManager::instance().loadSettingsPaths(deviceId, video, photo)) {
        qDebug() << "自动匹配历史路径:" << deviceId;
        setVideoPath(video);
        setPhotoPath(photo);
    } else {
        qDebug() << "未找到设备历史路径:" << deviceId;
    }
}
