#pragma execution_character_set("utf-8")

#include "photoswidget.h"

#include "model/database_manager.h"

#include <QCoreApplication>
#include <QDate>
#include <QDateEdit>
#include <QDialog>
#include <QDir>
#include <QFileInfo>
#include <QFrame>
#include <QGridLayout>
#include <QShowEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QToolButton>
#include <QVBoxLayout>
#include <QDebug>

PhotoPreviewDialog::PhotoPreviewDialog(const QString &filePath, QWidget *parent)
    : QDialog(parent)
    , m_preview(new QLabel(this))
{
    setWindowTitle("图片预览");
    resize(900, 600);

    m_preview->setAlignment(Qt::AlignCenter);
    m_preview->setObjectName("preview");

    QPixmap pix(filePath);
    if (pix.isNull()) {
        m_preview->setText("无法打开图片");
    } else {
        m_preview->setPixmap(pix.scaled(size() * 0.9, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation));
    }

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(16, 16, 16, 16);
    layout->addWidget(m_preview);

}

PhotosWidget::PhotosWidget(QWidget *parent)
    : QWidget(parent)
    , m_title(new QLabel("现场图片", this))
    , m_subTitle(new QLabel("图片查看与管理", this))
    , m_emptyHint(new QLabel("该日期暂无图片", this))
    , m_dateEdit(new QDateEdit(this))
    , m_scrollArea(new QScrollArea(this))
    , m_listPanel(new QWidget(this))
    , m_grid(new QGridLayout())
    , m_loadMore(new QPushButton("加载更多", this))
    , m_back(new QPushButton("返回", this))
    , m_pageSize(6)
    , m_visibleCount(6)
{
    setWindowTitle("现场图片");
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
    const QString headerIconPath = resolveIcon("图片.png");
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

    auto *centerLayout = new QVBoxLayout();
    centerLayout->addWidget(m_scrollArea, 1);
    centerLayout->addWidget(m_emptyHint);

    auto *bottomRow = new QHBoxLayout();
    bottomRow->addStretch(1);
    bottomRow->addWidget(m_loadMore);
    bottomRow->addSpacing(16);
    bottomRow->addWidget(m_back);
    bottomRow->addStretch(1);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(24, 20, 24, 20);
    layout->setSpacing(16);
    layout->addWidget(headerBar);
    layout->addLayout(centerLayout, 1);
    layout->addLayout(bottomRow);

    m_loadMore->setFixedSize(140, 44);
    m_back->setFixedSize(140, 44);
    QFont btnFont = m_loadMore->font();
    btnFont.setPointSize(11);
    btnFont.setBold(true);
    m_loadMore->setFont(btnFont);
    m_back->setFont(btnFont);

    m_loadMore->setObjectName("primaryButton");
    m_back->setObjectName("ghostButton");

    connect(m_back, &QPushButton::clicked, this, &PhotosWidget::backClicked);
    connect(m_loadMore, &QPushButton::clicked, this, [this]() {
        if (m_records.isEmpty()) {
            return;
        }
        m_visibleCount = qMin(m_visibleCount + m_pageSize, m_records.size());
        refreshGrid();
        m_scrollArea->verticalScrollBar()->setValue(0);
    });
    connect(m_dateEdit, &QDateEdit::dateChanged, this, [this](const QDate &date) {
        reloadForDate(date);
    });

    QString latestDate;
    if (DatabaseManager::instance().loadLatestPhotoDate(latestDate)) {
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
    qDebug() << "进入现场图片界面";
}

void PhotosWidget::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    QString latestDate;
    if (DatabaseManager::instance().loadLatestPhotoDate(latestDate)) {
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

void PhotosWidget::reloadForDate(const QDate &date)
{
    m_records.clear();
    QList<DatabaseManager::SourceRecord> records;
    if (!DatabaseManager::instance().loadPhotoSourcesByDate(date.toString("yyyy-MM-dd"), records)) {
        qWarning() << "读取图片列表失败，日期:" << date.toString("yyyy-MM-dd");
    }
    for (const auto &record : records) {
        PhotoItem item;
        item.date = record.date;
        item.path = record.path;
        m_records.push_back(item);
    }
    m_visibleCount = m_pageSize;
    refreshGrid();
    qDebug() << "加载图片日期:" << date.toString("yyyy-MM-dd") << "count:" << m_records.size();
}

void PhotosWidget::refreshGrid()
{
    //清理旧卡片
    while (auto *item = m_grid->takeAt(0)) {
        if (item->widget()) {
            item->widget()->deleteLater();
        }
        delete item;
    }

    const int total = m_records.size();
    const int showCount = qMin(m_visibleCount, total);

    m_emptyHint->setVisible(total == 0);
    m_scrollArea->setVisible(total > 0);
    m_loadMore->setEnabled(showCount < total);

    int row = 0;
    int col = 0;
    for (int i = 0; i < showCount; ++i) {
        const auto &item = m_records.at(i);
        auto *btn = new QToolButton(m_listPanel);
        btn->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
        btn->setIconSize(QSize(220, 140));
        btn->setMinimumSize(240, 190);

        QPixmap pix(item.path);
        if (pix.isNull()) {
            QPixmap placeholder(220, 140);
            placeholder.fill(QColor("#e2e8f0"));
            QPainter painter(&placeholder);
            painter.setPen(QColor("#64748b"));
            painter.drawText(placeholder.rect(), Qt::AlignCenter, "无预览");
            painter.end();
            btn->setIcon(QIcon(placeholder));
        } else {
            btn->setIcon(QIcon(pix.scaled(220, 140, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation)));
        }

        const QString name = QFileInfo(item.path).fileName();
        QString timeText = item.date.mid(11, 8);
        if (timeText.trimmed().isEmpty()) {
            timeText = "--:--:--";
        }
        btn->setText(QString("%1\n%2").arg(name, timeText));

        connect(btn, &QToolButton::clicked, this, [this, item]() {
            PhotoPreviewDialog dialog(item.path, this);
            dialog.exec();
        });

        m_grid->addWidget(btn, row, col);
        col++;
        if (col >= 3) {
            col = 0;
            row++;
        }
    }
}
