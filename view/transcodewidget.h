#ifndef TRANSCODEWIDGET_H
#define TRANSCODEWIDGET_H

#include <QWidget>
#include <QList>
#include <QDate>
#include <QObject>
#include <QHash>
#include <QPixmap>

class QLabel;
class QPushButton;
class QDateEdit;
class QGridLayout;
class QComboBox;
class QLineEdit;
class QProgressBar;
class QScrollArea;
class QToolButton;
class QButtonGroup;
class QShowEvent;

class TranscodeWorker : public QObject
{
    Q_OBJECT

public:
    TranscodeWorker(const QString &src, const QString &dst);

public slots:
    void run();

signals:
    void finished(bool ok, const QString &message);

private:
    QString m_src;
    QString m_dst;
};

class TranscodeWidget : public QWidget
{
    Q_OBJECT

public:
    explicit TranscodeWidget(QWidget *parent = nullptr);
    ~TranscodeWidget();

signals:
    void backClicked();

private:
    void showEvent(QShowEvent *event) override;
    void reloadForDate(const QDate &date);
    void refreshGrid();
    void startTranscode();
    QString buildOutputPath(const QString &srcPath, const QString &ext, const QString &outputDir) const;
    QPixmap buildThumbnail(const QString &filePath);

    QLabel *m_title;
    QLabel *m_subTitle;
    QLabel *m_emptyHint;
    QDateEdit *m_dateEdit;
    QScrollArea *m_scrollArea;
    QWidget *m_listPanel;
    QGridLayout *m_grid;
    QComboBox *m_formatBox;
    QLineEdit *m_outputPath;
    QPushButton *m_browse;
    QPushButton *m_confirm;
    QPushButton *m_back;
    QProgressBar *m_progress;
    QButtonGroup *m_buttonGroup;

    struct VideoItem {
        QString date;
        QString path;
    };

    QList<VideoItem> m_records;
    int m_selectedIndex;
    bool m_transcoding;
    QHash<QString, QPixmap> m_thumbCache;
};

#endif //录像转码
