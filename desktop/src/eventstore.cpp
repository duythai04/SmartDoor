#include "eventstore.h"

#include <QDir>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QVariant>

EventStore::EventStore() {
    const QString directory = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (directory.isEmpty() || !QDir().mkpath(directory)) {
        error_ = "Không tạo được thư mục dữ liệu.";
        return;
    }

    path_ = QDir(directory).filePath("smartdoor.sqlite");
    database_ = QSqlDatabase::addDatabase("QSQLITE", "smartdoor_events");
    database_.setDatabaseName(path_);
    if (!database_.open()) {
        error_ = database_.lastError().text();
        return;
    }

    QSqlQuery query(database_);
    if (!query.exec("CREATE TABLE IF NOT EXISTS events ("
                    "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                    "time TEXT NOT NULL, mode INTEGER NOT NULL,"
                    "event TEXT NOT NULL, result TEXT NOT NULL)")) {
        error_ = query.lastError().text();
        return;
    }
    if (!query.exec("CREATE INDEX IF NOT EXISTS event_mode_id ON events(mode,id)")) {
        error_ = query.lastError().text();
        return;
    }
    ready_ = true;
}

EventStore::~EventStore() {
    const QString name = database_.connectionName();
    if (database_.isOpen()) database_.close();
    database_ = QSqlDatabase();
    if (!name.isEmpty()) QSqlDatabase::removeDatabase(name);
}

bool EventStore::available() const { return ready_; }
QString EventStore::error() const { return error_; }
QString EventStore::path() const { return path_; }

QList<EventRecord> EventStore::load(bool demo) {
    QList<EventRecord> rows;
    if (!ready_) return rows;

    QSqlQuery query(database_);
    query.prepare("SELECT time,event,result FROM events WHERE mode=? ORDER BY id DESC LIMIT 1000");
    query.addBindValue(demo ? 1 : 0);
    if (!query.exec()) {
        error_ = query.lastError().text();
        ready_ = false;
        return rows;
    }

    while (query.next()) {
        const QDateTime time = QDateTime::fromString(query.value(0).toString(), Qt::ISODateWithMs);
        if (time.isValid()) {
            rows.append(EventRecord{time, query.value(1).toString(), query.value(2).toString()});
        }
    }
    return rows;
}

bool EventStore::append(bool demo, const EventRecord &record) {
    if (!ready_) return false;

    QSqlQuery query(database_);
    query.prepare("INSERT INTO events(time,mode,event,result) VALUES(?,?,?,?)");
    query.addBindValue(record.time.toUTC().toString(Qt::ISODateWithMs));
    query.addBindValue(demo ? 1 : 0);
    query.addBindValue(record.event);
    query.addBindValue(record.result);
    if (!query.exec()) {
        error_ = query.lastError().text();
        ready_ = false;
        return false;
    }
    return true;
}
