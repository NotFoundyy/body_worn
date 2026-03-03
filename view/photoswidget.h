#ifndef PHOTOSWIDGET_H
#define PHOTOSWIDGET_H

#include <QWidget>
#include <QList>
#include <QDialog>
#include <QScrollArea>
#include <QDate>
#include <QShowEvent>

class QLabel;
class QPushButton;
class QDateEdit;
class QGridLayout;

class PhotoPreviewDialog : public QDialog
{
    Q_OBJECT

public:
    explicit PhotoPreviewDialog(const QString &filePath, QWidget *parent = nullptr);

private:
    QLabel *m_preview;
};

class PhotosWidget : public QWidget
{
    Q_OBJECT

public:
    explicit PhotosWidget(QWidget *parent = nullptr);

signals:
    void backClicked();

private:
    void showEvent(QShowEvent *event) override;
    void reloadForDate(const QDate &date);
    void refreshGrid();

    QLabel *m_title;
    QLabel *m_subTitle;
    QLabel *m_emptyHint;
    QDateEdit *m_dateEdit;
    QScrollArea *m_scrollArea;
    QWidget *m_listPanel;
    QGridLayout *m_grid;
    QPushButton *m_loadMore;
    QPushButton *m_back;

    struct PhotoItem {
        QString date;
        QString path;
    };

    QList<PhotoItem> m_records;
    int m_pageSize;
    int m_visibleCount;
};

#endif //现场图片
