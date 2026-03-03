#pragma execution_character_set("utf-8")

#include "logwidget.h"

#include "model/database_manager.h"

#include <QAbstractItemView>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QLabel>
#include <QPixmap>
#include <QPushButton>
#include <QShowEvent>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>
#include <QDebug>

LogWidget::LogWidget(QWidget *parent)
    : QWidget(parent)
    , m_title(new QLabel("操作日志", this))
    , m_hint(new QLabel("暂无操作日志", this))
    , m_table(new QTableWidget(this))
    , m_prev(new QPushButton("上一页", this))
    , m_next(new QPushButton("下一页", this))
    , m_pageInfo(new QLabel(this))
    , m_back(new QPushButton("返回", this))
    , m_pageSize(10)
    , m_currentPage(1)
    , m_totalPages(0)
    , m_totalCount(0)
{
    setWindowTitle("操作日志");
    resize(900, 620);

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
    auto *subtitle = new QLabel("系统操作记录", this);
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
    const QString headerIconPath = resolveIcon("日志.png");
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

    m_hint->setAlignment(Qt::AlignCenter);
    m_hint->setObjectName("emptyHint");

    m_table->setColumnCount(4);
    m_table->setHorizontalHeaderLabels(QStringList() << "时间" << "用户" << "操作" << "详情");
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->verticalHeader()->setVisible(false);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setAlternatingRowColors(true);
    m_table->setShowGrid(false);
    m_table->setObjectName("logTable");

    m_prev->setFixedSize(110, 36);
    m_next->setFixedSize(110, 36);
    m_back->setFixedSize(120, 38);
    m_prev->setObjectName("pageButton");
    m_next->setObjectName("pageButton");
    m_back->setObjectName("ghostButton");

    auto *pageRow = new QHBoxLayout();
    pageRow->addStretch(1);
    pageRow->addWidget(m_prev);
    pageRow->addSpacing(12);
    pageRow->addWidget(m_pageInfo);
    pageRow->addSpacing(12);
    pageRow->addWidget(m_next);
    pageRow->addStretch(1);

    auto *buttonRow = new QHBoxLayout();
    buttonRow->addStretch(1);
    buttonRow->addWidget(m_back);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(32, 28, 32, 28);
    layout->setSpacing(18);
    layout->addWidget(headerBar);
    layout->addWidget(m_table, 1);
    layout->addWidget(m_hint);
    layout->addLayout(pageRow);
    layout->addLayout(buttonRow);

    connect(m_back, &QPushButton::clicked, this, &LogWidget::backClicked);
    connect(m_prev, &QPushButton::clicked, this, [this]() {
        if (m_currentPage > 1) {
            m_currentPage--;
            reloadLogs();
        }
    });
    connect(m_next, &QPushButton::clicked, this, [this]() {
        if (m_currentPage < m_totalPages) {
            m_currentPage++;
            reloadLogs();
        }
    });
    qDebug() << "进入操作日志界面";
}

void LogWidget::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    reloadLogs();
}

void LogWidget::reloadLogs()
{
    //分页读取操作日志
    m_totalCount = DatabaseManager::instance().countOperationLogs();
    m_totalPages = (m_totalCount == 0) ? 0 : (m_totalCount + m_pageSize - 1) / m_pageSize;
    if (m_totalPages == 0) {
        m_currentPage = 0;
    } else if (m_currentPage < 1) {
        m_currentPage = 1;
    } else if (m_currentPage > m_totalPages) {
        m_currentPage = m_totalPages;
    }

    m_table->clearContents();
    m_table->setRowCount(0);

    QList<DatabaseManager::OperationLog> logs;
    if (m_totalCount > 0) {
        const int offset = (m_currentPage - 1) * m_pageSize;
        if (!DatabaseManager::instance().loadOperationLogs(offset, m_pageSize, logs)) {
            qWarning() << "读取操作日志失败，offset:" << offset << "limit:" << m_pageSize;
        }
    }
    qDebug() << "刷新操作日志:" << m_currentPage << "/" << m_totalPages << "count:" << m_totalCount;

    m_table->setRowCount(logs.size());
    for (int i = 0; i < logs.size(); ++i) {
        const auto &log = logs.at(i);
        QString userText = "系统";
        if (!log.account.isEmpty()) {
            userText = log.account;
            if (!log.name.isEmpty()) {
                userText = QString("%1（%2）").arg(log.account, log.name);
            }
        }
        m_table->setItem(i, 0, new QTableWidgetItem(log.time));
        m_table->setItem(i, 1, new QTableWidgetItem(userText));
        m_table->setItem(i, 2, new QTableWidgetItem(log.action));
        m_table->setItem(i, 3, new QTableWidgetItem(log.detail));
    }

    const bool hasData = (m_totalCount > 0);
    m_table->setVisible(hasData);
    m_hint->setVisible(!hasData);
    m_prev->setEnabled(m_currentPage > 1);
    m_next->setEnabled(m_currentPage < m_totalPages);
    updatePageInfo();
}

void LogWidget::updatePageInfo()
{
    if (m_totalCount == 0) {
        m_pageInfo->setText("0 / 0");
        return;
    }
    m_pageInfo->setText(QString("第 %1 / %2 页，共 %3 条")
                        .arg(m_currentPage)
                        .arg(m_totalPages)
                        .arg(m_totalCount));
}
