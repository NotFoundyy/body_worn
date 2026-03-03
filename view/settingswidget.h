#ifndef SETTINGSWIDGET_H
#define SETTINGSWIDGET_H

#include <QWidget>

class QLineEdit;
class QLabel;
class QPushButton;
class QTimer;
class QComboBox;
class QComboBox;

class SettingsWidget : public QWidget
{
    Q_OBJECT

public:
    explicit SettingsWidget(QWidget *parent = nullptr);
    QString deviceId() const;
    QString storageTotal() const;
    QString storageRemain() const;
    QString videoPath() const;
    QString photoPath() const;
    QString selectedCameraName() const;
    void setStatusText(const QString &text);
    void setVideoPath(const QString &path);
    void setPhotoPath(const QString &path);
    void clearStoragePaths();
    void autoCheckStorage(const QString &pathHint = QString());
    void autoFillPaths(const QString &deviceId);

signals:
    void confirmClicked();
    void cancelClicked();
    void browseVideoClicked();
    void browsePhotoClicked();

private:
    void startCheckAnimation();
    void stopCheckAnimation(const QString &finalText);

    QLabel *m_status;
    QLabel *m_subStatus;
    QTimer *m_animTimer;
    int m_animStep;
    //递增标识用于防止旧的检测回调覆盖新结果
    int m_checkToken;
    QLineEdit *m_deviceId;
    QLineEdit *m_storageTotal;
    QLineEdit *m_storageRemain;
    QLineEdit *m_videoPath;
    QLineEdit *m_photoPath;
    QComboBox *m_cameraSelect;
    QPushButton *m_videoBrowse;
    QPushButton *m_photoBrowse;
    QPushButton *m_ok;
    QPushButton *m_cancel;
};

#endif //设置界面
