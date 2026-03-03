#pragma execution_character_set("utf-8")

#include "loginwidget.h"

#include "model/database_manager.h"
#include "view/registerdialog.h"

#include <QComboBox>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QIcon>
#include <QLineEdit>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QDebug>
#include <QShowEvent>
#include <QSize>
#include <QVBoxLayout>

namespace {
QString buildCaptcha()
{
    const QString chars = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
    QString code;
    code.reserve(4);
    for (int i = 0; i < 4; ++i) {
        const int idx = QRandomGenerator::global()->bounded(chars.size());
        code.append(chars.at(idx));
    }
    return code;
}
}

CaptchaLabel::CaptchaLabel(QWidget *parent)
    : QLabel(parent)
{
    setMinimumSize(78, 36);
    setAlignment(Qt::AlignCenter);
    setObjectName("captchaCode");
    setCode(buildCaptcha());
}

void CaptchaLabel::setCode(const QString &code)
{
    m_code = code;
    update();
}

QString CaptchaLabel::code() const
{
    return m_code;
}

void CaptchaLabel::paintEvent(QPaintEvent *event)
{
    QLabel::paintEvent(event);
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    //噪点
    for (int i = 0; i < 80; ++i) {
        const int x = QRandomGenerator::global()->bounded(width());
        const int y = QRandomGenerator::global()->bounded(height());
        const QColor color(120 + QRandomGenerator::global()->bounded(120),
                           120 + QRandomGenerator::global()->bounded(120),
                           120 + QRandomGenerator::global()->bounded(120));
        p.setPen(color);
        p.drawPoint(x, y);
    }

    //干扰线
    for (int i = 0; i < 4; ++i) {
        const int x1 = QRandomGenerator::global()->bounded(width());
        const int y1 = QRandomGenerator::global()->bounded(height());
        const int x2 = QRandomGenerator::global()->bounded(width());
        const int y2 = QRandomGenerator::global()->bounded(height());
        p.setPen(QPen(QColor(120, 140, 180, 180), 1));
        p.drawLine(x1, y1, x2, y2);
    }

    //文字
    QFont font = p.font();
    font.setPointSize(12);
    font.setBold(true);
    p.setFont(font);
    p.setPen(QColor(60, 80, 120));
    p.drawText(rect(), Qt::AlignCenter, m_code);
}

void CaptchaLabel::mousePressEvent(QMouseEvent *event)
{
    Q_UNUSED(event)
    setCode(buildCaptcha());
}

LoginWidget::LoginWidget(QWidget *parent)
    : QWidget(parent)
    , m_deviceId(new QComboBox(this))
    , m_account(new QLineEdit(this))
    , m_password(new QLineEdit(this))
    , m_captchaInput(new QLineEdit(this))
    , m_captchaCode(new CaptchaLabel(this))
    , m_login(new QPushButton("登录", this))
    , m_cancel(new QPushButton("取消", this))
    , m_register(new QPushButton("注册", this))
    , m_togglePwd(new QPushButton(this))
{
    setWindowTitle("登录界面");
    resize(520, 560);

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

    auto *title = new QLabel("登录界面", this);
    auto *subtitle = new QLabel("执法终端身份验证", this);
    title->setObjectName("pageTitle");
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
    const QString headerIconPath = resolveIcon("logo.png");
    if (!headerIconPath.isEmpty()) {
        headerIcon->setPixmap(QPixmap(headerIconPath).scaled(22, 22, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    }
    header->addWidget(headerIcon);
    auto *titleStack = new QVBoxLayout();
    titleStack->setSpacing(2);
    titleStack->addWidget(title);
    titleStack->addWidget(subtitle);
    header->addLayout(titleStack);
    header->addStretch(1);

    m_deviceId->setEditable(false);
    m_deviceId->setMinimumHeight(36);

    const QRegularExpression regex("^[A-Za-z0-9]{0,10}$");
    m_account->setValidator(new QRegularExpressionValidator(regex, this));
    m_password->setValidator(new QRegularExpressionValidator(regex, this));
    m_captchaInput->setValidator(new QRegularExpressionValidator(QRegularExpression("^[A-Za-z0-9]{0,4}$"), this));

    m_password->setEchoMode(QLineEdit::Password);

    auto *form = new QVBoxLayout();

    auto *row1 = new QHBoxLayout();
    row1->addWidget(new QLabel("设备编号", this));
    row1->addWidget(m_deviceId, 1);

    auto *row2 = new QHBoxLayout();
    row2->addWidget(new QLabel("警员编号", this));
    row2->addWidget(m_account, 1);

    auto *row3 = new QHBoxLayout();
    row3->addWidget(new QLabel("密    码", this));
    row3->addWidget(m_password, 1);
    row3->addWidget(m_togglePwd);

    auto *row4 = new QHBoxLayout();
    row4->addWidget(new QLabel("验 证 码", this));
    row4->addWidget(m_captchaInput, 1);
    row4->addWidget(m_captchaCode);

    form->addLayout(row1);
    form->addSpacing(12);
    form->addLayout(row2);
    form->addSpacing(12);
    form->addLayout(row3);
    form->addSpacing(12);
    form->addLayout(row4);

    auto *buttonRow = new QHBoxLayout();
    buttonRow->addStretch(1);
    buttonRow->addWidget(m_login);
    buttonRow->addSpacing(36);
    buttonRow->addWidget(m_cancel);
    buttonRow->addSpacing(24);
    buttonRow->addWidget(m_register);
    buttonRow->addStretch(1);

    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(70, 40, 70, 50);
    mainLayout->setSpacing(24);
    mainLayout->addWidget(headerBar);
    mainLayout->addLayout(form);
    mainLayout->addSpacing(10);
    mainLayout->addLayout(buttonRow);

    m_login->setFixedWidth(120);
    m_cancel->setFixedWidth(120);
    m_register->setFixedWidth(120);
    m_login->setFixedHeight(40);
    m_cancel->setFixedHeight(40);
    m_register->setFixedHeight(40);

    m_togglePwd->setFixedSize(40, 36);
    m_togglePwd->setObjectName("togglePwd");
    m_login->setObjectName("primaryButton");
    m_cancel->setObjectName("ghostButton");
    m_register->setObjectName("ghostButton");

    const QString eyeOpen = resolveIcon("eye_open.png");
    const QString eyeClose = resolveIcon("eye_close.png");
    if (!eyeClose.isEmpty()) {
        m_togglePwd->setIcon(QIcon(eyeClose));
        m_togglePwd->setIconSize(QSize(22, 22));
    } else {
        m_togglePwd->setText("明/密");
    }

    QStringList deviceIds;
    if (DatabaseManager::instance().loadDeviceIds(deviceIds)) {
        m_deviceId->addItems(deviceIds);
        qDebug() << "加载设备编号数量:" << deviceIds.size();
    } else {
        qWarning() << "加载设备编号失败或为空";
    }

    connect(m_togglePwd, &QPushButton::clicked, this, [this, eyeOpen, eyeClose]() {
        const bool isPassword = (m_password->echoMode() == QLineEdit::Password);
        m_password->setEchoMode(isPassword ? QLineEdit::Normal : QLineEdit::Password);
        const QString &iconPath = isPassword ? eyeOpen : eyeClose;
        if (!iconPath.isEmpty()) {
            m_togglePwd->setIcon(QIcon(iconPath));
        } else {
            m_togglePwd->setText(isPassword ? "密" : "明");
        }
    });

    connect(m_login, &QPushButton::clicked, this, [this]() {
        const QString deviceId = m_deviceId->currentText().trimmed();
        const QString account = m_account->text().trimmed();
        const QString password = m_password->text().trimmed();
        const QString captcha = m_captchaInput->text().trimmed();

        if (deviceId.isEmpty()) {
            QMessageBox::warning(this, "提示", "设备编号不能为空");
            return;
        }

        if (account.isEmpty() || password.isEmpty()) {
            QMessageBox::warning(this, "提示", "警员编号或密码不能为空");
            return;
        }

        if (account.length() < 6 || account.length() > 10) {
            QMessageBox::warning(this, "提示", "警员编号长度应为6-10位字母或数字");
            return;
        }

        if (password.length() < 6 || password.length() > 10) {
            QMessageBox::warning(this, "提示", "密码长度应为6-10位字母或数字");
            return;
        }

        if (captcha.isEmpty() || captcha.compare(m_captchaCode->code(), Qt::CaseInsensitive) != 0) {
            QMessageBox::warning(this, "提示", "验证码不正确");
            m_captchaCode->setCode(buildCaptcha());
            qWarning() << "验证码校验失败";
            return;
        }

        if (!DatabaseManager::instance().validateUser(account, password)) {
            QMessageBox::warning(this, "提示", "账号或密码不正确");
            qWarning() << "登录失败:" << account;
            DatabaseManager::instance().addOperationLog(-1, "登录失败", QString("账号：%1").arg(account));
            return;
        }

        qDebug() << "登录成功:" << account;
        const int userId = DatabaseManager::instance().userIdByAccount(account);
        DatabaseManager::instance().addOperationLog(userId, "登录成功", QString("账号：%1").arg(account));
        emit loginClicked(account);
    });

    connect(m_cancel, &QPushButton::clicked, this, [this]() {
        resetForm();
        qDebug() << "登录界面取消";
        DatabaseManager::instance().addOperationLog(-1, "取消登录", "");
        emit cancelClicked();
    });

    connect(m_register, &QPushButton::clicked, this, [this]() {
        RegisterDialog dialog(this);
        if (dialog.exec() == QDialog::Accepted) {
            const QString newAccount = dialog.account();
            if (!newAccount.isEmpty()) {
                m_account->setText(newAccount);
                qDebug() << "注册成功回填账号:" << newAccount;
            }
        }
    });
}

void LoginWidget::resetForm()
{
    m_account->clear();
    m_password->clear();
    m_captchaInput->clear();
    m_captchaCode->setCode(buildCaptcha());
    m_password->setEchoMode(QLineEdit::Password);
    //重置时默认刷新验证码
    qDebug() << "登录表单已重置";
}

void LoginWidget::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    resetForm();
}
