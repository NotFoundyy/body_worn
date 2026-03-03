#pragma execution_character_set("utf-8")

#include "startupwidget.h"

#include <QDebug>
#include <QPainter>
#include <QTimer>

StartupWidget::StartupWidget(QWidget *parent)
    : QWidget(parent)
    , m_timer(new QTimer(this))
    , m_frame(0)
    , m_scanRadius(40.0)
    , m_scanSpeed(4.0)
    , m_done(false)
{
    qDebug() << "开机动画启动";
    setWindowTitle("开机中...");
    resize(900, 540);

    m_timer->setInterval(16);
    connect(m_timer, &QTimer::timeout, this, [this]() { tick(); });
    m_timer->start();
}

void StartupWidget::tick()
{
    if (m_done) {
        return;
    }

    m_frame++;
    const qreal maxR = qMin(width(), height()) * 0.55;
    m_scanRadius += m_scanSpeed;
    if (m_scanRadius > maxR) {
        m_scanRadius = 40.0;
    }

    if (m_frame > 240) {
        m_done = true;
        m_timer->stop();
        update();
        qDebug() << "开机动画完成";
        emit finished();
        return;
    }

    update();
}

void StartupWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const QColor bgTop(10, 18, 28);
    const QColor bgBottom(6, 10, 16);
    QLinearGradient bg(0, 0, 0, height());
    bg.setColorAt(0.0, bgTop);
    bg.setColorAt(1.0, bgBottom);
    p.fillRect(rect(), bg);

    //网格噪点
    p.setPen(QPen(QColor(40, 60, 80, 35), 1));
    const int grid = 24;
    for (int x = 0; x < width(); x += grid) {
        p.drawLine(x, 0, x, height());
    }
    for (int y = 0; y < height(); y += grid) {
        p.drawLine(0, y, width(), y);
    }

    const QPointF center(width() * 0.5, height() * 0.5);
    const qreal ringMax = qMin(width(), height()) * 0.35;

    //扫描圈
    QPen ringPen(QColor(70, 200, 220, 160), 2);
    p.setPen(ringPen);
    p.setBrush(Qt::NoBrush);
    p.drawEllipse(center, m_scanRadius, m_scanRadius);

    //中心准星
    p.setPen(QPen(QColor(180, 220, 235, 140), 2));
    p.drawLine(QPointF(center.x() - 40, center.y()), QPointF(center.x() - 10, center.y()));
    p.drawLine(QPointF(center.x() + 10, center.y()), QPointF(center.x() + 40, center.y()));
    p.drawLine(QPointF(center.x(), center.y() - 40), QPointF(center.x(), center.y() - 10));
    p.drawLine(QPointF(center.x(), center.y() + 10), QPointF(center.x(), center.y() + 40));
    p.setPen(QPen(QColor(110, 160, 190, 120), 1));
    p.drawEllipse(center, ringMax * 0.35, ringMax * 0.35);
    p.drawEllipse(center, ringMax * 0.6, ringMax * 0.6);

    //角标框线
    const int pad = 26;
    const int len = 36;
    p.setPen(QPen(QColor(90, 170, 210, 140), 2));
    p.drawLine(pad, pad, pad + len, pad);
    p.drawLine(pad, pad, pad, pad + len);
    p.drawLine(width() - pad, pad, width() - pad - len, pad);
    p.drawLine(width() - pad, pad, width() - pad, pad + len);
    p.drawLine(pad, height() - pad, pad + len, height() - pad);
    p.drawLine(pad, height() - pad, pad, height() - pad - len);
    p.drawLine(width() - pad, height() - pad, width() - pad - len, height() - pad);
    p.drawLine(width() - pad, height() - pad, width() - pad, height() - pad - len);

    //HUD顶部文字
    p.setPen(QColor(210, 230, 240));
    QFont font = p.font();
    font.setPointSize(14);
    font.setBold(true);
    p.setFont(font);
    p.drawText(QRectF(16, 10, width() - 32, 24), Qt::AlignCenter, "执法记录仪");

    //REC指示灯闪烁
    const bool recOn = (m_frame / 20) % 2 == 0;
    QColor recColor = recOn ? QColor(240, 60, 60) : QColor(120, 40, 40);
    p.setPen(Qt::NoPen);
    p.setBrush(recColor);
    p.drawEllipse(QPointF(width() - 110, 36), 6, 6);
    p.setPen(QColor(220, 220, 220));
    p.setFont(QFont(font.family(), 11, QFont::Bold));
    p.drawText(QRectF(width() - 95, 26, 60, 20), Qt::AlignLeft | Qt::AlignVCenter, "REC");

    //状态文字
    p.setPen(QColor(160, 200, 220));
    QFont infoFont(font.family(), 10);
    p.setFont(infoFont);
    QString status = m_done ? "检测完成" : "设备自检中...";
    QFontMetrics fm(infoFont);
    const QString line1 = fm.elidedText(QString("STATUS: %1").arg(status), Qt::ElideRight, width() - 48);
    const QString line2 = fm.elidedText(QString("INIT: %1").arg("初始化摄像头/麦克风/内存中..."), Qt::ElideRight, width() - 48);
    p.drawText(QRectF(24, height() - 88, width() - 48, 18), Qt::AlignLeft | Qt::AlignVCenter, line1);
    p.drawText(QRectF(24, height() - 68, width() - 48, 18), Qt::AlignLeft | Qt::AlignVCenter, line2);

    //进度条
    const qreal progress = qMin(1.0, m_frame / 240.0);
    QRectF barRect(24, height() - 48, width() - 48, 8);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(40, 70, 90));
    p.drawRoundedRect(barRect, 4, 4);
    QRectF fillRect = barRect;
    fillRect.setWidth(barRect.width() * progress);
    p.setBrush(QColor(80, 200, 220));
    p.drawRoundedRect(fillRect, 4, 4);

    //完成提示
    p.setPen(QColor(230, 230, 230));
    p.setFont(QFont(font.family(), 16, QFont::Bold));
    QString text = m_done ? "开机成功" : "开机中...";
    p.drawText(QRectF(0, height() * 0.68, width(), 28), Qt::AlignCenter, text);
}
