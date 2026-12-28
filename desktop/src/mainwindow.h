#pragma once
#include <QMainWindow>
#include <QDateTime>
#include <QTimer>
#include "seriallink.h"
#include "eventstore.h"

class QLabel;
class QPushButton;
class QComboBox;
class QLineEdit;
class QStackedWidget;
class QTableWidget;
class QWidget;
class LockVisual;
class TrendChart;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
private:
    enum class State { Unknown, Locked, Unlocked, Denied, Blocked };
    SerialLink link_;
    QTimer timer_;
    State state_ = State::Locked;
    bool demo_ = true;
    bool protocolReady_ = false;
    bool receivedState_ = false;
    int granted_ = 0;
    int denied_ = 0;
    int attempts_ = 0;
    int pollTick_ = 0;
    qint64 deadline_ = 0;
    qint64 lastReply_ = 0;
    bool authPending_ = false;
    qint64 authDeadline_ = 0;
    bool pinCapability_ = false;
    bool changePending_ = false;
    qint64 changeDeadline_ = 0;
    QString demoPin_ = "1234";
    EventStore store_;
    QList<EventRecord> events_;

    QStackedWidget *pages_;
    QLabel *pageTitle_;
    QLabel *pageSubtitle_;
    QLabel *modeLabel_;
    QLabel *connectionLabel_;
    QLabel *stateLabel_;
    QLabel *stateDescription_;
    QLabel *remainingLabel_;
    QLabel *grantedLabel_;
    QLabel *deniedLabel_;
    QLabel *attemptsLabel_;
    QLabel *historyCount_;
    QLabel *feedback_;
    QLabel *deviceInfo_;
    QLabel *clock_;
    LockVisual *lockVisual_;
    QComboBox *portBox_;
    QPushButton *connectButton_;
    QPushButton *demoButton_;
    QPushButton *submitButton_;
    QPushButton *lockButton_;
    QPushButton *navDashboard_;
    QPushButton *navHistory_;
    QPushButton *navSettings_;
    QLineEdit *pin_;
    QTableWidget *recent_;
    QTableWidget *history_;
    QTableWidget *alerts_;
    QLabel *alertsCount_;
    QLabel *databaseInfo_;
    QLabel *pinFeedback_;
    QLabel *pinCapabilityLabel_;
    QLabel *statsSummary_;
    TrendChart *trend_;
    QPushButton *navPassword_;
    QPushButton *navAlerts_;
    QPushButton *navStats_;
    QPushButton *changeButton_;
    QLineEdit *pinOld_;
    QLineEdit *pinNew_;
    QLineEdit *pinConfirm_;
    QLineEdit *historySearch_;
    QComboBox *historyResult_;
    QComboBox *historyPeriod_;

    void buildUi();
    QWidget *buildDashboard();
    QWidget *buildHistory();
    QWidget *buildSettings();
    QWidget *buildPassword();
    QWidget *buildAlerts();
    QWidget *buildStatistics();
    void changePin();
    void clearPinFields();
    void refreshHistory();
    void refreshLogs();
    void refreshPorts();
    void switchPage(int index);
    void setDemo(bool demo);
    void resetSession();
    void updateUi();
    void updateTick();
    void receiveLine(const QString &line);
    void submitPin();
    void lockNow();
    void demoUnlock();
    void demoReject(const QString &event = "Xác thực mã PIN");
    void setState(State state, int seconds = 0);
    int remainingSeconds() const;
    void record(const QString &event, const QString &result);
    void exportCsv();
    bool canControl() const;
};
