#pragma once

#include <QDateTime>
#include <QList>
#include <QSqlDatabase>
#include <QString>

struct EventRecord {
    QDateTime time;
    QString event;
    QString result;
};

class EventStore {
public:
    EventStore();
    ~EventStore();
    bool available() const;
    QString error() const;
    QString path() const;
    QList<EventRecord> load(bool demo);
    bool append(bool demo, const EventRecord &record);
private:
    QSqlDatabase database_;
    QString path_;
    QString error_;
    bool ready_ = false;
};
