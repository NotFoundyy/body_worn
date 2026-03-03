#pragma execution_character_set("utf-8")

#include "controller/maincontroller.h"
#include "model/database_manager.h"
#include "model/ffmpeg_manager.h"
#include "view/mainwindow.h"
#include "view/startupwidget.h"

#include <QApplication>
#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QFont>
#include <QIcon>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    QFont font("KaiTi");
    a.setFont(font);
    //全局窗口图标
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
    const QString appIconPath = resolveIcon("icon.png");
    if (!appIconPath.isEmpty()) {
        a.setWindowIcon(QIcon(appIconPath));
        qDebug() << "应用图标:" << appIconPath;
    } else {
        qWarning() << "未找到应用图标，跳过设置";
    }
    const char *kAppStyle = R"(
        QWidget {
            background: #f6f7f9;
            color: #111827;
        }
        QLabel {
            color: #111827;
        }
        QLabel#statusLabel,
        QLabel#timeLabel,
        QLabel#fileLabel,
        QLabel#tipLabel {
            color: #6b7280;
        }
        QLabel#deviceLabel {
            color: #111827;
            font-size: 11pt;
        }
        QLabel#pageLabel {
            color: #6b7280;
            font-weight: 600;
        }
        QLabel#emptyHint {
            color: #94a3b8;
            font-size: 11pt;
            padding: 10px;
        }
        QLineEdit,
        QComboBox,
        QDateEdit,
        QDateTimeEdit,
        QAbstractSpinBox {
            background: #ffffff;
            border: 1px solid #d1d5db;
            border-radius: 8px;
            padding: 6px 10px;
        }
        QLineEdit:focus,
        QComboBox:focus,
        QDateEdit:focus,
        QDateTimeEdit:focus,
        QAbstractSpinBox:focus {
            border: 1px solid #2563eb;
        }
        QPushButton,
        QToolButton {
            background: #ffffff;
            border: 1px solid #d1d5db;
            border-radius: 10px;
            padding: 6px 14px;
        }
        QPushButton:hover,
        QToolButton:hover {
            border-color: #94a3b8;
        }
        QPushButton:pressed,
        QToolButton:pressed {
            background: #f3f4f6;
        }
        QPushButton:checked {
            background: #eef2ff;
            border-color: #2563eb;
        }
        QToolButton:checked {
            border-color: #2563eb;
            background: #eef2ff;
        }
        QPushButton#primaryButton {
            background: #2563eb;
            border-color: #2563eb;
            color: #ffffff;
        }
        QPushButton#primaryButton:hover {
            background: #1d4ed8;
            border-color: #1d4ed8;
        }
        QPushButton#ghostButton {
            background: #ffffff;
        }
        QPushButton#pageButton {
            background: #f9fafb;
        }
        QPushButton#loginButton {
            background: #eef2ff;
            border-color: #c7d2fe;
        }
        QPushButton#loginButton:hover {
            border-color: #a5b4fc;
        }
        QLabel#preview,
        QLabel#videoPanel {
            background: #0b1220;
            color: #cbd5f5;
            border: 1px solid #1f2937;
            border-radius: 14px;
        }
        QWidget#rightPanel,
        QWidget#listPanel,
        QWidget#dashboardPanel,
        QWidget#todayPanel,
        QWidget#pageHeader {
            background: transparent;
            border: none;
            border-bottom: 1px solid #e5e7eb;
            border-radius: 0px;
        }
        QLabel#headerAccent {
            background: qlineargradient(x1:0,y1:0,x2:0,y2:1, stop:0 #0ea5e9, stop:1 #2563eb);
            border-radius: 3px;
        }
        QLabel#headerIcon {
            background: transparent;
            border: none;
            padding: 0px;
        }
        QLabel#pageTitle {
            color: #0f172a;
            font-size: 18pt;
            font-weight: 700;
        }
        QLabel#pageSubtitle {
            color: #64748b;
            font-size: 9pt;
            letter-spacing: 0.3px;
        }
        QLabel[pill="true"],
        QLabel#statusLabel[pill="true"],
        QLabel#timeLabel[pill="true"] {
            background: #f1f5f9;
            border: 1px solid #e2e8f0;
            border-radius: 10px;
            padding: 4px 8px;
            color: #0f172a;
        }
        QWidget#actionPanel {
            background: transparent;
        }
        QLabel#dashTitle {
            color: #374151;
            font-weight: 600;
        }
        QTableWidget#logTable {
            background: #ffffff;
            border: 1px solid #e5e7eb;
            border-radius: 10px;
        }
        QToolButton {
            background: #ffffff;
            border: 1px solid #e5e7eb;
            border-radius: 12px;
            padding: 6px;
        }
        QToolButton:hover {
            border-color: #94a3b8;
        }
        QToolButton:checked {
            background: #eef2ff;
            border-color: #2563eb;
        }
        QHeaderView::section {
            background: #f3f4f6;
            color: #6b7280;
            padding: 6px;
            border: none;
        }
        QLabel#captchaCode {
            background: #f3f4f6;
            border: 1px solid #d1d5db;
            border-radius: 8px;
            font-weight: bold;
        }
        QPushButton#togglePwd {
            padding: 0;
            border-radius: 8px;
        }
        QSlider::groove:horizontal {
            height: 6px;
            background: #e5e7eb;
            border-radius: 3px;
        }
        QSlider::handle:horizontal {
            width: 14px;
            margin: -4px 0;
            border-radius: 7px;
            background: #2563eb;
        }
        QProgressBar {
            border: 1px solid #e5e7eb;
            border-radius: 8px;
            background: #f9fafb;
            text-align: center;
            height: 16px;
        }
        QProgressBar::chunk {
            background: #2563eb;
            border-radius: 8px;
        }
        QLabel#todayTitle {
            color: #6b7280;
            font-size: 10pt;
        }
        QLabel#todayTotal {
            color: #111827;
            font-size: 18pt;
            font-weight: 700;
        }
        QLabel#todayValue {
            color: #111827;
            font-weight: 600;
        }
        QLabel#todayVideoDot {
            background: #2563eb;
            border-radius: 4px;
        }
        QLabel#todayPhotoDot {
            background: #16a34a;
            border-radius: 4px;
        }
        QScrollArea {
            background: transparent;
        }
    )";
    a.setStyleSheet(QString::fromUtf8(kAppStyle));
    qDebug() << "应用启动";
    if (!DatabaseManager::instance().init()) {
        qWarning() << "数据库初始化失败";
        return -1;
    }
    qDebug() << "数据库初始化完成";
    QString preferredCamera;
    if (DatabaseManager::instance().loadPreferredCameraName(preferredCamera)) {
        FfmpegManager::instance().setPreferredCameraName(preferredCamera);
        qDebug() << "加载摄像头首选项:" << preferredCamera;
    }

    MainWindow w;
    MainController controller(&w);

    StartupWidget startup;
    QObject::connect(&startup, &StartupWidget::finished, &startup, [&]() {
        qDebug() << "开机动画结束";
        controller.handleStartupFinished();
        startup.close();
    });
    qDebug() << "显示开机动画";
    startup.show();

    return a.exec();
}
