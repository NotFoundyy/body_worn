#ifndef STARTUPWIDGET_H
#define STARTUPWIDGET_H

#include <QWidget>

class QTimer;

class StartupWidget : public QWidget
{
    Q_OBJECT

public:
    explicit StartupWidget(QWidget *parent = nullptr);

signals:
    void finished();

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    void tick();

    QTimer *m_timer;
    int m_frame;
    qreal m_scanRadius;
    qreal m_scanSpeed;
    bool m_done;
};

#endif //开机动画
