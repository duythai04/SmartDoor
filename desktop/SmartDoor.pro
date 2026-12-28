QT += core gui widgets serialport sql
CONFIG += c++17
TEMPLATE = app
TARGET = SmartDoor
SOURCES += src/main.cpp src/mainwindow.cpp src/seriallink.cpp src/eventstore.cpp
HEADERS += src/mainwindow.h src/seriallink.h src/eventstore.h
