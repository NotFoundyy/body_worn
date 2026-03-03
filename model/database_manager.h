#ifndef DATABASE_MANAGER_H
#define DATABASE_MANAGER_H

#include <QSqlDatabase>
#include <QString>
#include <QStringList>
#include <QList>

class DatabaseManager
{
public:
    static DatabaseManager &instance();

    struct SourceRecord {
        QString date;
        QString path;
        int state;
    };

    struct OperationLog {
        QString time;
        QString account;
        QString name;
        QString action;
        QString detail;
    };

    bool init();
    QSqlDatabase database() const;
    QString databasePath() const;
    bool isFirstRun() const;
    bool saveSettings(const QString &deviceId,
                      const QString &storageTotal,
                      const QString &storageRemain,
                      const QString &videoPath,
                      const QString &photoPath);
    bool loadSettingsPaths(const QString &deviceId, QString &videoPath, QString &photoPath) const;
    bool loadLatestDeviceId(QString &deviceId) const;
    bool loadDeviceIds(QStringList &deviceIds) const;
    bool validateUser(const QString &account, const QString &password) const;
    bool userExists(const QString &account) const;
    bool createUser(const QString &account, const QString &name, const QString &password) const;
    int userIdByAccount(const QString &account) const;
    bool addSourceRecord(int userId, const QString &date, const QString &type, const QString &path) const;
    bool markSourceRecordReady(const QString &path) const;
    bool loadLatestVideoDate(QString &date) const;
    bool loadVideoSourcesByDate(const QString &date, QList<SourceRecord> &records) const;
    bool loadLatestPhotoDate(QString &date) const;
    bool loadPhotoSourcesByDate(const QString &date, QList<SourceRecord> &records) const;
    bool addOperationLog(int userId, const QString &action, const QString &detail) const;
    int countOperationLogs() const;
    bool loadOperationLogs(int offset, int limit, QList<OperationLog> &logs) const;
    bool savePreferredCameraName(const QString &name) const;
    bool loadPreferredCameraName(QString &name) const;

private:
    DatabaseManager();
    ~DatabaseManager();

    DatabaseManager(const DatabaseManager &) = delete;
    DatabaseManager &operator=(const DatabaseManager &) = delete;

    bool open();
    bool ensureSchema();

    QString m_dbPath;
    QSqlDatabase m_db;
};

#endif //数据库管理器
