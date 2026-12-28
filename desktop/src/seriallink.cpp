#include "seriallink.h"

SerialLink::SerialLink(QObject *parent) : QObject(parent) {
    connect(&port_, &QSerialPort::readyRead, this, [this] {
        const QByteArray bytes = port_.readAll();
        for (char ch : bytes) {
            if (ch == '\n') {
                if (!discarding_) {
                    const QString line = QString::fromLatin1(buffer_).trimmed();
                    if (!line.isEmpty()) emit lineReceived(line);
                }
                buffer_.clear();
                discarding_ = false;
            } else if (ch != '\r' && !discarding_) {
                if (buffer_.size() < 256) buffer_.append(ch);
                else {
                    buffer_.clear();
                    discarding_ = true;
                }
            }
        }
    });
    connect(&port_, &QSerialPort::errorOccurred, this,
            [this](QSerialPort::SerialPortError error) {
        if (error == QSerialPort::NoError) return;
        if (error == QSerialPort::ResourceError || error == QSerialPort::DeviceNotFoundError) {
            const QString message = port_.errorString();
            close();
            emit errorOccurred(message);
        }
    });
}

bool SerialLink::open(const QString &portName) {
    close();
    port_.setPortName(portName);
    port_.setBaudRate(QSerialPort::Baud9600);
    port_.setDataBits(QSerialPort::Data8);
    port_.setParity(QSerialPort::NoParity);
    port_.setStopBits(QSerialPort::OneStop);
    port_.setFlowControl(QSerialPort::NoFlowControl);
    if (!port_.open(QIODevice::ReadWrite)) {
        emit errorOccurred(port_.errorString());
        return false;
    }
    emit connectionChanged(true);
    return true;
}

void SerialLink::close() {
    const bool wasOpen = port_.isOpen();
    if (wasOpen) port_.close();
    buffer_.clear();
    discarding_ = false;
    if (wasOpen) emit connectionChanged(false);
}

bool SerialLink::isOpen() const { return port_.isOpen(); }

void SerialLink::send(const QString &command) {
    if (port_.isOpen()) {
        const QByteArray bytes = command.toLatin1() + '\n';
        if (port_.write(bytes) < 0) emit errorOccurred(port_.errorString());
    }
}
