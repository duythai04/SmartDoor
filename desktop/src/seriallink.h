#pragma once
#include <QObject>
#include <QSerialPort>

class SerialLink : public QObject {
    Q_OBJECT
public:
    explicit SerialLink(QObject *parent = nullptr);
    bool open(const QString &portName);
    void close();
    bool isOpen() const;
    void send(const QString &command);
signals:
    void lineReceived(const QString &line);
    void connectionChanged(bool connected);
    void errorOccurred(const QString &message);
private:
    QSerialPort port_;
    QByteArray buffer_;
    bool discarding_ = false;
};
