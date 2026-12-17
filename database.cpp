#include "database.h"

#include <QDir>
#include <QFileInfo>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>

Database::Database(const QString &connectionName)
    : m_connectionName(connectionName)
{
}

Database::~Database()
{
    {
        QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
        if (db.isValid() && db.isOpen())
            db.close();
    }
    QSqlDatabase::removeDatabase(m_connectionName);
}

void Database::setError(QString *target, const QString &message)
{
    if (target)
        *target = message;
}

bool Database::open(QString *error)
{
    if (!QSqlDatabase::isDriverAvailable(QStringLiteral("QSQLITE"))) {
        setError(error, QStringLiteral("Драйвер QSQLITE недоступен. Доступные драйверы: %1")
                            .arg(QSqlDatabase::drivers().join(QStringLiteral(", "))));
        return false;
    }

    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (dataDir.isEmpty() || !QDir().mkpath(dataDir)) {
        setError(error, QStringLiteral("Не удалось создать каталог пользовательских данных: %1").arg(dataDir));
        return false;
    }
    m_path = QDir(dataDir).filePath(QStringLiteral("phonebook.db"));

    QSqlDatabase db = QSqlDatabase::contains(m_connectionName)
                          ? QSqlDatabase::database(m_connectionName)
                          : QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connectionName);
    db.setDatabaseName(m_path);
    if (!db.open()) {
        setError(error, QStringLiteral("Не удалось открыть базу данных: %1").arg(db.lastError().text()));
        return false;
    }
    return true;
}

bool Database::ensureSchema(QString *error)
{
    QSqlQuery query(connection());
    if (!query.exec(QStringLiteral(
            "CREATE TABLE IF NOT EXISTS contacts ("
            "id INTEGER PRIMARY KEY AUTOINCREMENT,"
            "name TEXT NOT NULL,"
            "phone TEXT NOT NULL UNIQUE,"
            "email TEXT,"
            "grp TEXT NOT NULL DEFAULT 'Общие')"))) {
        setError(error, QStringLiteral("Не удалось создать таблицу: %1").arg(query.lastError().text()));
        return false;
    }
    if (!query.exec(QStringLiteral("CREATE INDEX IF NOT EXISTS idx_contacts_name ON contacts(name)"))) {
        setError(error, QStringLiteral("Не удалось создать индекс: %1").arg(query.lastError().text()));
        return false;
    }
    return true;
}

QSqlDatabase Database::connection() const
{
    return QSqlDatabase::database(m_connectionName, false);
}

QString Database::path() const { return m_path; }

int Database::contactCount() const
{
    QSqlQuery query(connection());
    if (query.exec(QStringLiteral("SELECT COUNT(*) FROM contacts")) && query.next())
        return query.value(0).toInt();
    return -1;
}

QString Database::firstPhone() const
{
    QSqlQuery query(connection());
    if (query.exec(QStringLiteral("SELECT phone FROM contacts ORDER BY id LIMIT 1")) && query.next())
        return query.value(0).toString();
    return {};
}

bool Database::bulkInsert(const QList<Contact> &contacts, QString *error)
{
    QSqlDatabase db = connection();
    if (!db.isOpen()) {
        setError(error, QStringLiteral("База данных не открыта"));
        return false;
    }
    if (!db.transaction()) {
        setError(error, QStringLiteral("Не удалось начать транзакцию: %1").arg(db.lastError().text()));
        return false;
    }

    QSqlQuery query(db);
    if (!query.prepare(QStringLiteral("INSERT INTO contacts(name, phone, email, grp) VALUES(?, ?, ?, ?)"))) {
        const QString message = query.lastError().text();
        db.rollback();
        setError(error, message);
        return false;
    }

    for (const Contact &contact : contacts) {
        query.bindValue(0, contact.name);
        query.bindValue(1, contact.phone);
        query.bindValue(2, contact.email);
        query.bindValue(3, contact.group);
        if (!query.exec()) {
            const QString message = query.lastError().text();
            db.rollback();
            setError(error, QStringLiteral("Пакет отменён: %1").arg(message));
            return false;
        }
    }
    if (!db.commit()) {
        const QString message = db.lastError().text();
        db.rollback();
        setError(error, QStringLiteral("Не удалось зафиксировать транзакцию: %1").arg(message));
        return false;
    }
    return true;
}

bool Database::seedIfEmpty(QString *error)
{
    if (contactCount() != 0)
        return true;
    const QList<Contact> samples = {
        {QStringLiteral("Иванов Иван"), QStringLiteral("+79001112233"), QStringLiteral("ivanov@example.com"), QStringLiteral("Работа")},
        {QStringLiteral("Петрова Анна"), QStringLiteral("+79002223344"), QStringLiteral("petrova@example.com"), QStringLiteral("Работа")},
        {QStringLiteral("Сидоров Пётр"), QStringLiteral("+79003334455"), QStringLiteral("sidorov@example.com"), QStringLiteral("Семья")},
        {QStringLiteral("Кузнецова Ольга"), QStringLiteral("+79004445566"), QStringLiteral("olga@example.com"), QStringLiteral("Друзья")},
        {QStringLiteral("Смирнов Алексей"), QStringLiteral("+79005556677"), QStringLiteral("alex@example.com"), QStringLiteral("Друзья")}
    };
    return bulkInsert(samples, error);
}
