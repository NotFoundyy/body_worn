#ifndef LOGWIDGET_H
#define LOGWIDGET_H

#include <QWidget>

class QLabel;
class QPushButton;
class QTableWidget;
class QShowEvent;

class LogWidget : public QWidget
{
    Q_OBJECT

public:
    explicit LogWidget(QWidget *parent = nullptr);

signals:
    void backClicked();

private:
    void showEvent(QShowEvent *event) override;
    void reloadLogs();
    void updatePageInfo();

    QLabel *m_title;
    QLabel *m_hint;
    QTableWidget *m_table;
    QPushButton *m_prev;
    QPushButton *m_next;
    QLabel *m_pageInfo;
    QPushButton *m_back;

    int m_pageSize;
    int m_currentPage;
    int m_totalPages;
    int m_totalCount;
};

#endif //操作日志
