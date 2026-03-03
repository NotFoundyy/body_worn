#pragma execution_character_set("utf-8")

#include "registerdialog.h"

#include "model/database_manager.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPixmap>
#include <QPushButton>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QDebug>
#include <QVBoxLayout>

RegisterDialog::RegisterDialog(QWidget *parent)
    : QDialog(parent)
    , m_account(new QLineEdit(this))
    , m_name(new QLineEdit(this))
    , m_password(new QLineEdit(this))
    , m_confirm(new QLineEdit(this))
    , m_ok(new QPushButton("确定", this))
    , m_cancel(new QPushButton("取消", this))
{
    setWindowTitle("注册界面");
    resize(520, 520);
    qDebug() << "打开注册界面";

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

    auto *title = new QLabel("注册界面", this);
    auto *subtitle = new QLabel("创建新账号", this);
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

    const QRegularExpression regex("^[A-Za-z0-9]{0,10}$");
    m_account->setValidator(new QRegularExpressionValidator(regex, this));
    m_password->setValidator(new QRegularExpressionValidator(regex, this));
    m_confirm->setValidator(new QRegularExpressionValidator(regex, this));
    m_name->setMaxLength(8);

    m_password->setEchoMode(QLineEdit::Password);
    m_confirm->setEchoMode(QLineEdit::Password);

    auto *form = new QVBoxLayout();

    auto *row1 = new QHBoxLayout();
    row1->addWidget(new QLabel("警员编号", this));
    row1->addWidget(m_account, 1);

    auto *row2 = new QHBoxLayout();
    row2->addWidget(new QLabel("警员姓名", this));
    row2->addWidget(m_name, 1);

    auto *row3 = new QHBoxLayout();
    row3->addWidget(new QLabel("密    码", this));
    row3->addWidget(m_password, 1);

    auto *row4 = new QHBoxLayout();
    row4->addWidget(new QLabel("确认密码", this));
    row4->addWidget(m_confirm, 1);

    form->addLayout(row1);
    form->addSpacing(12);
    form->addLayout(row2);
    form->addSpacing(12);
    form->addLayout(row3);
    form->addSpacing(12);
    form->addLayout(row4);

    auto *buttonRow = new QHBoxLayout();
    buttonRow->addStretch(1);
    buttonRow->addWidget(m_ok);
    buttonRow->addSpacing(36);
    buttonRow->addWidget(m_cancel);
    buttonRow->addStretch(1);

    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(70, 40, 70, 50);
    mainLayout->setSpacing(22);
    mainLayout->addWidget(headerBar);
    mainLayout->addLayout(form);
    mainLayout->addSpacing(10);
    mainLayout->addLayout(buttonRow);

    m_ok->setFixedWidth(140);
    m_cancel->setFixedWidth(140);
    m_ok->setFixedHeight(40);
    m_cancel->setFixedHeight(40);
    m_ok->setObjectName("primaryButton");
    m_cancel->setObjectName("ghostButton");

    connect(m_ok, &QPushButton::clicked, this, [this]() { tryRegister(); });
    connect(m_cancel, &QPushButton::clicked, this, [this]() {
        qDebug() << "取消注册";
        reject();
    });
}

QString RegisterDialog::account() const
{
    return m_account->text().trimmed();
}

void RegisterDialog::tryRegister()
{
    const QString accountText = m_account->text().trimmed();
    const QString nameText = m_name->text().trimmed();
    const QString pwdText = m_password->text().trimmed();
    const QString confirmText = m_confirm->text().trimmed();

    if (accountText.isEmpty() || nameText.isEmpty() || pwdText.isEmpty() || confirmText.isEmpty()) {
        QMessageBox::warning(this, "提示", "注册信息不能为空");
        return;
    }

    if (accountText.length() < 6 || accountText.length() > 10) {
        QMessageBox::warning(this, "提示", "警员编号长度应为6-10位字母或数字");
        return;
    }

    if (nameText.length() < 2 || nameText.length() > 8) {
        QMessageBox::warning(this, "提示", "警员姓名长度应为2-8位字符");
        return;
    }

    if (pwdText.length() < 6 || pwdText.length() > 10) {
        QMessageBox::warning(this, "提示", "密码长度应为6-10位字母或数字");
        return;
    }

    if (pwdText != confirmText) {
        QMessageBox::warning(this, "提示", "两次密码输入不一致");
        return;
    }

    if (DatabaseManager::instance().userExists(accountText)) {
        QMessageBox::warning(this, "提示", "该警员编号已存在");
        qWarning() << "注册失败，账号已存在:" << accountText;
        DatabaseManager::instance().addOperationLog(-1, "注册失败", QString("账号已存在：%1").arg(accountText));
        return;
    }

    if (!DatabaseManager::instance().createUser(accountText, nameText, pwdText)) {
        QMessageBox::warning(this, "提示", "注册失败");
        qWarning() << "注册写入失败:" << accountText;
        DatabaseManager::instance().addOperationLog(-1, "注册失败", QString("写入失败：%1").arg(accountText));
        return;
    }

    QMessageBox::information(this, "提示", "注册成功");
    qDebug() << "注册成功:" << accountText;
    const int userId = DatabaseManager::instance().userIdByAccount(accountText);
    DatabaseManager::instance().addOperationLog(userId, "注册成功", QString("账号：%1").arg(accountText));
    accept();
}
