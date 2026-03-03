#ifndef PLAYBACKWIDGET_H
#define PLAYBACKWIDGET_H

#include <QWidget>
#include <QHash>
#include <QDate>
#include <QList>
#include <QToolButton>
#include <QImage>

class QLabel;
class QPushButton;
class QDateEdit;
class QGridLayout;
class QButtonGroup;
class QSlider;
class QMouseEvent;
class FfmpegPlayer;
class QThread;
class QResizeEvent;
class QShowEvent;

class PlaybackItemButton : public QToolButton
{
    Q_OBJECT

public:
    explicit PlaybackItemButton(int index, QWidget *parent = nullptr);

signals:
    void doubleClicked(int index);

protected:
    void mouseDoubleClickEvent(QMouseEvent *event) override;

private:
    int m_index;
};

class PlaybackPlayerWidget : public QWidget
{
    Q_OBJECT

public:
    explicit PlaybackPlayerWidget(const QList<QString> &paths, int index, int userId, QWidget *parent = nullptr);
    ~PlaybackPlayerWidget();

signals:
    void backClicked();

private:
    void playAt(int index);
    void updateTimeLabel(qint64 position, qint64 duration);
    QString resolveCaptureDir() const;
    void updateVideoFrame(const QImage &image);
    void resizeEvent(QResizeEvent *event) override;

    QLabel *m_title;
    QLabel *m_fileLabel;
    QLabel *m_statusLabel;
    QPushButton *m_back;
    QPushButton *m_play;
    QPushButton *m_prev;
    QPushButton *m_next;
    QPushButton *m_capture;
    QPushButton *m_speed1;
    QPushButton *m_speed15;
    QPushButton *m_speed2;
    QLabel *m_timeLabel;
    QSlider *m_progress;
    FfmpegPlayer *m_player;
    QLabel *m_video;
    QImage m_lastFrame;
    QList<QString> m_paths;
    int m_index;
    bool m_sliderPressed;
    QString m_sourcePath;
    int m_userId;
    QThread *m_playerThread;
};

class PlaybackWidget : public QWidget
{
    Q_OBJECT

public:
    explicit PlaybackWidget(QWidget *parent = nullptr);
    void setCurrentUserId(int userId);

signals:
    void backClicked();

protected:
    void showEvent(QShowEvent *event) override;

private:
    void reloadForDate(const QDate &date);
    void refreshPage();
    void clearGrid();
    QPixmap buildThumbnail(const QString &filePath);
    void openPlayer(int index);

    QLabel *m_title;
    QLabel *m_subTitle;
    QLabel *m_emptyHint;
    QDateEdit *m_dateEdit;
    QWidget *m_listPanel;
    QGridLayout *m_grid;
    QButtonGroup *m_group;
    QPushButton *m_prev;
    QPushButton *m_next;
    QLabel *m_pageLabel;
    QPushButton *m_confirm;
    QPushButton *m_back;

    struct PlaybackItem {
        QString date;
        QString path;
    };

    QList<PlaybackItem> m_records;
    QHash<QString, QPixmap> m_thumbCache;
    int m_page;
    int m_pageSize;
    int m_selectedIndex;
    int m_userId;
};

#endif //录像回放
