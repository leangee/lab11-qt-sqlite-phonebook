#ifndef DATABASE_H
#define DATABASE_H

#include <QSqlDatabase>
#include <QString>
#include <QList>

struct Contact
{
    QString name;
    QString phone;
    QString email;
    QString group;
};

class Database
{
public:
    explicit Database(const QString &connectionName = QStringLiteral("phonebook"));
    ~Database();
    Database(const Database &) = delete;
    Database &operator=(const Database &) = delete;

    bool open(QString *error = nullptr);
    bool ensureSchema(QString *error = nullptr);
    bool seedIfEmpty(QString *error = nullptr);
    bool bulkInsert(const QList<Contact> &contacts, QString *error = nullptr);
    QSqlDatabase connection() const;
    QString path() const;
    int contactCount() const;
    QString firstPhone() const;

private:
    static void setError(QString *target, const QString &message);
    QString m_connectionName;
    QString m_path;
};

#endif
