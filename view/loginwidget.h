#ifndef LOGINWIDGET_H
#define LOGINWIDGET_H

#include <QLabel>
#include <QWidget>

class QComboBox;
class QLineEdit;
class QPushButton;

class CaptchaLabel : public QLabel
{
    Q_OBJECT

public:
    explicit CaptchaLabel(QWidget *parent = nullptr);
    void setCode(const QString &code);
    QString code() const;

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;

private:
    QString m_code;
};

class LoginWidget : public QWidget
{
    Q_OBJECT

public:
    explicit LoginWidget(QWidget *parent = nullptr);
    void resetForm();
protected:
    void showEvent(QShowEvent *event) override;
signals:
    void loginClicked(const QString &account);
    void cancelClicked();

private:
    QComboBox *m_deviceId;
    QLineEdit *m_account;
    QLineEdit *m_password;
    QLineEdit *m_captchaInput;
    CaptchaLabel *m_captchaCode;
    QPushButton *m_login;
    QPushButton *m_cancel;
    QPushButton *m_register;
    QPushButton *m_togglePwd;
};

#endif //登录界面
