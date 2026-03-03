#include "database_manager.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>
#include <QDebug>

DatabaseManager &DatabaseManager::instance()
{
    static DatabaseManager inst;
    return inst;
}

DatabaseManager::DatabaseManager()
{
    const QString baseDir = QCoreApplication::applicationDirPath();
    QDir dir(baseDir);
    m_dbPath = dir.filePath("body_worn.db");
    m_db = QSqlDatabase::addDatabase("QSQLITE");
    m_db.setDatabaseName(m_dbPath);
}

DatabaseManager::~DatabaseManager()
{
    if (m_db.isOpen()) {
        m_db.close();
    }
}

bool DatabaseManager::init()
{
//    qDebug() << "数据库路径:" << m_dbPath;
    if (!open()) {
        return false;
    }
    return ensureSchema();
}

QSqlDatabase DatabaseManager::database() const
{
    return m_db;
}

QString DatabaseManager::databasePath() const
{
    return m_dbPath;
}

bool DatabaseManager::open()
{
    if (m_db.isOpen()) {
        qDebug() << "数据库已经打开:" << m_dbPath;
        return true;
    }
    if (!m_db.open()) {
        qWarning() << "打开数据库失败！" << m_db.lastError();
        return false;
    }
    qDebug() << "打开数据库:" << m_dbPath;
    return true;
}

bool DatabaseManager::ensureSchema()
{
    QSqlQuery query(m_db);
    if (!query.exec(
            "CREATE TABLE IF NOT EXISTS app_meta ("
            "key TEXT PRIMARY KEY,"
            "value TEXT"
            ")")) {
        qWarning() << "创建状态表失败：" << query.lastError();
        return false;
    }

    if (!query.exec(
            "CREATE TABLE IF NOT EXISTS usr ("
            "uId INTEGER PRIMARY KEY AUTOINCREMENT,"
            "uAccount TEXT NOT NULL,"
            "uName TEXT NOT NULL,"
            "pwd TEXT NOT NULL,"
            "state INTEGER NOT NULL DEFAULT 1"
            ")")) {
        qWarning() << "创建user表失败:" << query.lastError();
        return false;
    }

    if (!query.exec(
            "CREATE TABLE IF NOT EXISTS source ("
            "id INTEGER PRIMARY KEY AUTOINCREMENT,"
            "uId INTEGER,"
            "date TEXT,"
            "type TEXT,"
            "path TEXT NOT NULL,"
            "state INTEGER DEFAULT 0,"
            "FOREIGN KEY(uId) REFERENCES usr(uId)"
            ")")) {
        qWarning() << "创建路径表失败:" << query.lastError();
        return false;
    }

    if (!query.exec("ALTER TABLE source ADD COLUMN state INTEGER DEFAULT 0")) {
        const QString errorText = query.lastError().text();
        if (!errorText.contains("duplicate", Qt::CaseInsensitive)) {
            qWarning() << "更新路径表字段失败:" << query.lastError();
            return false;
        }
    }
    if (!query.exec("UPDATE source SET state=1 WHERE state IS NULL")) {
        qWarning() << "更新路径表状态失败:" << query.lastError();
        return false;
    }

    if (!query.exec(
            "CREATE TABLE IF NOT EXISTS settings ("
            "id INTEGER PRIMARY KEY AUTOINCREMENT,"
            "device_id TEXT NOT NULL UNIQUE,"
            "storage_total TEXT,"
            "storage_remain TEXT,"
            "video_path TEXT,"
            "photo_path TEXT,"
            "created_at TEXT NOT NULL"
            ")")) {
        qWarning() << "创建设置表失败：" << query.lastError();
        return false;
    }

    if (!query.exec(
            "CREATE TABLE IF NOT EXISTS operation_log ("
            "id INTEGER PRIMARY KEY AUTOINCREMENT,"
            "uId INTEGER,"
            "action TEXT NOT NULL,"
            "detail TEXT,"
            "created_at TEXT NOT NULL,"
            "FOREIGN KEY(uId) REFERENCES usr(uId)"
            ")")) {
        qWarning() << "创建日志表失败：" << query.lastError();
        return false;
    }

    return true;
}

bool DatabaseManager::isFirstRun() const
{
    if (!m_db.isOpen()) {
        return true;
    }
    QSqlQuery query(m_db);
    if (!query.exec("SELECT value FROM app_meta WHERE key='first_run' LIMIT 1")) {
        return true;
    }
    if (!query.next()) {
        return true;
    }
    return query.value(0).toString() != "0";
}

bool DatabaseManager::saveSettings(const QString &deviceId,
                                   const QString &storageTotal,
                                   const QString &storageRemain,
                                   const QString &videoPath,
                                   const QString &photoPath)
{
    if (!m_db.isOpen()) {
        return false;
    }
    QSqlQuery query(m_db);
    query.prepare("INSERT INTO settings (device_id, storage_total, storage_remain, video_path, photo_path, created_at) "
                  "VALUES (?, ?, ?, ?, ?, datetime('now','localtime')) "
                  "ON CONFLICT(device_id) DO UPDATE SET "
                  "storage_total=excluded.storage_total, "
                  "storage_remain=excluded.storage_remain, "
                  "video_path=excluded.video_path, "
                  "photo_path=excluded.photo_path, "
                  "created_at=excluded.created_at");
    query.addBindValue(deviceId);
    query.addBindValue(storageTotal);
    query.addBindValue(storageRemain);
    query.addBindValue(videoPath);
    query.addBindValue(photoPath);
    if (!query.exec()) {
        qWarning() << "缓存设备刷新逻辑触发:" << query.lastError();
        return false;
    }

    QSqlQuery meta(m_db);
    meta.prepare("INSERT OR REPLACE INTO app_meta (key, value) VALUES ('first_run', '0')");
    if (!meta.exec()) {
        qWarning() << "缓存标first_run逻辑触发:" << meta.lastError();
        return false;
    }
    return true;
}

bool DatabaseManager::loadSettingsPaths(const QString &deviceId, QString &videoPath, QString &photoPath) const
{
    if (!m_db.isOpen()) {
        return false;
    }
    QSqlQuery query(m_db);
    query.prepare("SELECT video_path, photo_path FROM settings WHERE device_id = ? "
                  "ORDER BY created_at DESC LIMIT 1");
    query.addBindValue(deviceId);
    if (!query.exec()) {
        qWarning() << "读取设置路径失败:" << query.lastError();
        return false;
    }
    if (!query.next()) {
        return false;
    }
    videoPath = query.value(0).toString();
    photoPath = query.value(1).toString();
    return true;
}

bool DatabaseManager::loadLatestDeviceId(QString &deviceId) const
{
    if (!m_db.isOpen()) {
        return false;
    }
    QSqlQuery query(m_db);
    if (!query.exec("SELECT device_id FROM settings ORDER BY created_at DESC LIMIT 1")) {
        qWarning() << "读取设备编号失败:" << query.lastError();
        return false;
    }
    if (!query.next()) {
        return false;
    }
    deviceId = query.value(0).toString();
    return true;
}

bool DatabaseManager::loadDeviceIds(QStringList &deviceIds) const
{
    if (!m_db.isOpen()) {
        return false;
    }
    QSqlQuery query(m_db);
    if (!query.exec("SELECT DISTINCT device_id FROM settings ORDER BY created_at DESC")) {
        qWarning() << "读取设备列表失败:" << query.lastError();
        return false;
    }
    deviceIds.clear();
    while (query.next()) {
        deviceIds.push_back(query.value(0).toString());
    }
    return !deviceIds.isEmpty();
}

bool DatabaseManager::validateUser(const QString &account, const QString &password) const
{
    if (!m_db.isOpen()) {
        return false;
    }
    QSqlQuery query(m_db);
    query.prepare("SELECT uId FROM usr WHERE uAccount = ? AND pwd = ? AND state = 1 LIMIT 1");
    query.addBindValue(account);
    query.addBindValue(password);
    if (!query.exec()) {
        qWarning() << "登录验证失败:" << query.lastError();
        return false;
    }
    return query.next();
}

bool DatabaseManager::userExists(const QString &account) const
{
    if (!m_db.isOpen()) {
        return false;
    }
    QSqlQuery query(m_db);
    query.prepare("SELECT uId FROM usr WHERE uAccount = ? LIMIT 1");
    query.addBindValue(account);
    if (!query.exec()) {
        qWarning() << "查询用户失败:" << query.lastError();
        return false;
    }
    return query.next();
}

bool DatabaseManager::createUser(const QString &account, const QString &name, const QString &password) const
{
    if (!m_db.isOpen()) {
        return false;
    }
    QSqlQuery query(m_db);
    query.prepare("INSERT INTO usr (uAccount, uName, pwd, state) VALUES (?, ?, ?, 1)");
    query.addBindValue(account);
    query.addBindValue(name);
    query.addBindValue(password);
    if (!query.exec()) {
        qWarning() << "创建用户失败:" << query.lastError();
        return false;
    }
    return true;
}

int DatabaseManager::userIdByAccount(const QString &account) const
{
    if (!m_db.isOpen()) {
        return -1;
    }
    QSqlQuery query(m_db);
    query.prepare("SELECT uId FROM usr WHERE uAccount = ? LIMIT 1");
    query.addBindValue(account);
    if (!query.exec()) {
        qWarning() << "查询用户ID失败:" << query.lastError();
        return -1;
    }
    if (!query.next()) {
        return -1;
    }
    return query.value(0).toInt();
}

bool DatabaseManager::addSourceRecord(int userId, const QString &date, const QString &type, const QString &path) const
{
    if (!m_db.isOpen()) {
        return false;
    }
    QSqlQuery query(m_db);
    query.prepare("INSERT INTO source (uId, date, type, path, state) VALUES (?, ?, ?, ?, ?)");
    QVariant uidValue;
    if (userId > 0) {
        uidValue = userId;
    }
    query.addBindValue(uidValue);
    query.addBindValue(date);
    query.addBindValue(type);
    query.addBindValue(path);
    const int stateValue = (type == "video") ? 0 : 1;
    query.addBindValue(stateValue);
    if (!query.exec()) {
        qWarning() << "插入source失败:" << query.lastError();
        return false;
    }
    return true;
}

bool DatabaseManager::markSourceRecordReady(const QString &path) const
{
    if (!m_db.isOpen()) {
        return false;
    }
    QSqlQuery query(m_db);
    query.prepare("UPDATE source SET state=1 WHERE path = ?");
    query.addBindValue(path);
    if (!query.exec()) {
        qWarning() << "更新录像状态失败:" << query.lastError();
        return false;
    }
    return true;
}

bool DatabaseManager::loadLatestVideoDate(QString &date) const
{
    if (!m_db.isOpen()) {
        return false;
    }
    QSqlQuery query(m_db);
    if (!query.exec("SELECT date FROM source WHERE type='video' ORDER BY date DESC LIMIT 1")) {
        qWarning() << "读取最新录像日期失败:" << query.lastError();
        return false;
    }
    if (!query.next()) {
        return false;
    }
    date = query.value(0).toString();
    return !date.isEmpty();
}

bool DatabaseManager::loadVideoSourcesByDate(const QString &date, QList<SourceRecord> &records) const
{
    records.clear();
    if (!m_db.isOpen()) {
        return false;
    }
    QSqlQuery query(m_db);
    query.prepare("SELECT date, path, state FROM source "
                  "WHERE type='video' AND substr(date, 1, 10) = ? "
                  "ORDER BY date DESC");
    query.addBindValue(date);
    if (!query.exec()) {
        qWarning() << "读取录像列表失败:" << query.lastError();
        return false;
    }
    while (query.next()) {
        SourceRecord record;
        record.date = query.value(0).toString();
        record.path = query.value(1).toString();
        record.state = query.value(2).isNull() ? 1 : query.value(2).toInt();
        records.push_back(record);
    }
    return !records.isEmpty();
}

bool DatabaseManager::loadLatestPhotoDate(QString &date) const
{
    if (!m_db.isOpen()) {
        return false;
    }
    QSqlQuery query(m_db);
    if (!query.exec("SELECT date FROM source WHERE type='photo' ORDER BY date DESC LIMIT 1")) {
        qWarning() << "读取最新图片日期失败:" << query.lastError();
        return false;
    }
    if (!query.next()) {
        return false;
    }
    date = query.value(0).toString();
    return !date.isEmpty();
}

bool DatabaseManager::loadPhotoSourcesByDate(const QString &date, QList<SourceRecord> &records) const
{
    records.clear();
    if (!m_db.isOpen()) {
        return false;
    }
    QSqlQuery query(m_db);
    query.prepare("SELECT date, path, state FROM source "
                  "WHERE type='photo' AND substr(date, 1, 10) = ? "
                  "ORDER BY date DESC");
    query.addBindValue(date);
    if (!query.exec()) {
        qWarning() << "读取图片列表失败:" << query.lastError();
        return false;
    }
    while (query.next()) {
        SourceRecord record;
        record.date = query.value(0).toString();
        record.path = query.value(1).toString();
        record.state = query.value(2).isNull() ? 1 : query.value(2).toInt();
        records.push_back(record);
    }
    return !records.isEmpty();
}

bool DatabaseManager::addOperationLog(int userId, const QString &action, const QString &detail) const
{
    if (!m_db.isOpen()) {
        return false;
    }
    QSqlQuery query(m_db);
    query.prepare("INSERT INTO operation_log (uId, action, detail, created_at) "
                  "VALUES (?, ?, ?, datetime('now','localtime'))");
    QVariant uidValue;
    if (userId > 0) {
        uidValue = userId;
    }
    query.addBindValue(uidValue);
    query.addBindValue(action);
    query.addBindValue(detail);
    if (!query.exec()) {
        qWarning() << "写入操作日志失败:" << query.lastError();
        return false;
    }
    return true;
}

int DatabaseManager::countOperationLogs() const
{
    if (!m_db.isOpen()) {
        return 0;
    }
    QSqlQuery query(m_db);
    if (!query.exec("SELECT COUNT(*) FROM operation_log")) {
        qWarning() << "统计日志数量失败:" << query.lastError();
        return 0;
    }
    if (!query.next()) {
        return 0;
    }
    return query.value(0).toInt();
}

bool DatabaseManager::loadOperationLogs(int offset, int limit, QList<OperationLog> &logs) const
{
    logs.clear();
    if (!m_db.isOpen()) {
        return false;
    }
    QSqlQuery query(m_db);
    query.prepare("SELECT operation_log.created_at, usr.uAccount, usr.uName, "
                  "operation_log.action, operation_log.detail "
                  "FROM operation_log "
                  "LEFT JOIN usr ON usr.uId = operation_log.uId "
                  "ORDER BY operation_log.created_at DESC "
                  "LIMIT ? OFFSET ?");
    query.addBindValue(limit);
    query.addBindValue(offset);
    if (!query.exec()) {
        qWarning() << "读取操作日志失败:" << query.lastError();
        return false;
    }
    while (query.next()) {
        OperationLog log;
        log.time = query.value(0).toString();
        log.account = query.value(1).toString();
        log.name = query.value(2).toString();
        log.action = query.value(3).toString();
        log.detail = query.value(4).toString();
        logs.push_back(log);
    }
    return !logs.isEmpty();
}

bool DatabaseManager::savePreferredCameraName(const QString &name) const
{
    if (!m_db.isOpen()) {
        return false;
    }
    QSqlQuery query(m_db);
    query.prepare("INSERT OR REPLACE INTO app_meta (key, value) VALUES ('camera_name', ?)");
    query.addBindValue(name);
    if (!query.exec()) {
        qWarning() << "保存摄像头名称失败:" << query.lastError();
        return false;
    }
    return true;
}

bool DatabaseManager::loadPreferredCameraName(QString &name) const
{
    name.clear();
    if (!m_db.isOpen()) {
        return false;
    }
    QSqlQuery query(m_db);
    if (!query.exec("SELECT value FROM app_meta WHERE key='camera_name' LIMIT 1")) {
        qWarning() << "读取摄像头名称失败:" << query.lastError();
        return false;
    }
    if (!query.next()) {
        return false;
    }
    name = query.value(0).toString();
    return !name.isEmpty();
}
