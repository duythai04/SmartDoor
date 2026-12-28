#include "mainwindow.h"

#include <QApplication>
#include <QComboBox>
#include <QCheckBox>
#include <QVector>
#include <QFile>
#include <QFileDialog>
#include <QFrame>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QScrollArea>
#include <QSerialPortInfo>
#include <QStackedWidget>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QWidget>

namespace {
QLabel *label(const QString &text = {}, const QString &name = {}) {
    auto *l = new QLabel(text);
    l->setObjectName(name);
    l->setWordWrap(true);
    return l;
}
QPushButton *button(const QString &text, const QString &name = {}) {
    auto *b = new QPushButton(text);
    b->setObjectName(name);
    b->setCursor(Qt::PointingHandCursor);
    return b;
}
QFrame *card() {
    auto *f = new QFrame;
    f->setObjectName("card");
    return f;
}
QVBoxLayout *cardLayout(QWidget *w) {
    auto *l = new QVBoxLayout(w);
    l->setContentsMargins(20, 17, 20, 17);
    l->setSpacing(10);
    return l;
}
QTableWidget *activityTable() {
    auto *t = new QTableWidget(0, 3);
    t->setHorizontalHeaderLabels({"Thời gian", "Sự kiện", "Kết quả"});
    t->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    t->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    t->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    t->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    t->verticalHeader()->hide();
    t->verticalHeader()->setDefaultSectionSize(43);
    t->setSelectionBehavior(QAbstractItemView::SelectRows);
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->setAlternatingRowColors(true);
    t->setShowGrid(false);
    t->setFocusPolicy(Qt::NoFocus);
    return t;
}
bool isAlert(const EventRecord &event) {
    return event.result == "Từ chối" || event.result == "Tạm khóa" ||
           event.result == "Mất kết nối" || event.result == "Lỗi";
}

void appendRow(QTableWidget *table, const EventRecord &record) {
    const int row = table->rowCount();
    table->insertRow(row);
    const QStringList values = {
        record.time.toLocalTime().toString("dd/MM/yyyy HH:mm:ss"),
        record.event, record.result
    };
    for (int i = 0; i < values.size(); i++) {
        auto *item = new QTableWidgetItem(values[i]);
        if (i == 2) {
            QColor color("#53647d");
            if (record.result == "Thành công" || record.result == "Sẵn sàng")
                color = QColor("#15966c");
            else if (isAlert(record)) color = QColor("#cf4b59");
            item->setForeground(color);
        }
        table->setItem(row, i, item);
    }
}

QString csvField(QString field) {
    field.replace('"', "\"\"");
    return QStringLiteral("\"") + field + QStringLiteral("\"");
}
}

class LockVisual : public QWidget {
public:
    explicit LockVisual(QWidget *parent = nullptr) : QWidget(parent) {
        setMinimumSize(140, 148);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    }
    void change(bool unlocked, const QColor &color, bool known) {
        unlocked_ = unlocked; color_ = color; known_ = known; update();
    }
protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.translate(width() / 2.0, height() / 2.0);
        const qreal scale = qMin(width() / 160.0, height() / 160.0);
        p.scale(scale, scale);
        QColor faded = color_; faded.setAlpha(22);
        p.setPen(Qt::NoPen);
        p.setBrush(faded);
        p.drawEllipse(QPointF(0, 0), 71, 71);
        faded.setAlpha(20);
        p.setBrush(faded);
        p.drawEllipse(QPointF(0, 0), 58, 58);
        p.setPen(QPen(color_, 7, Qt::SolidLine, Qt::RoundCap));
        p.setBrush(Qt::NoBrush);
        if (unlocked_) p.drawArc(QRectF(-20, -51, 40, 47), 0, 180 * 16);
        else p.drawArc(QRectF(-20, -42, 40, 56), 0, 180 * 16);
        if (!unlocked_) {
            p.drawLine(QPointF(-20, -14), QPointF(-20, -5));
            p.drawLine(QPointF(20, -14), QPointF(20, -5));
        } else p.drawLine(QPointF(20, -28), QPointF(20, -5));
        p.setPen(Qt::NoPen); p.setBrush(color_);
        p.drawRoundedRect(QRectF(-35, -7, 70, 53), 12, 12);
        p.setBrush(Qt::white);
        p.drawEllipse(QPointF(0, 12), 6, 6);
        p.drawRoundedRect(QRectF(-3, 12, 6, 15), 3, 3);
        if (!known_) {
            p.setPen(Qt::white);
            QFont f = p.font(); f.setBold(true); f.setPixelSize(25); p.setFont(f);
            p.setBrush(color_); p.setPen(Qt::NoPen); p.drawRoundedRect(QRectF(-16, 2, 32, 36), 5, 5);
            p.setPen(Qt::white); p.drawText(QRectF(-16, 2, 32, 36), Qt::AlignCenter, "?");
        }
    }
private:
    bool unlocked_ = false;
    bool known_ = true;
    QColor color_ = QColor("#325eea");
};

class TrendChart : public QWidget {
public:
    explicit TrendChart(QWidget *parent = nullptr) : QWidget(parent) {
        setMinimumHeight(300);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    }
    void setEvents(const QList<EventRecord> &events) {
        success_.fill(0, 7);
        failure_.fill(0, 7);
        today_ = QDate::currentDate();
        for (const auto &event : events) {
            const int offset = int(event.time.toLocalTime().date().daysTo(today_));
            if (offset < 0 || offset >= 7 || !event.event.startsWith("Xác thực")) continue;
            if (event.result == "Thành công") success_[6 - offset]++;
            if (event.result == "Từ chối") failure_[6 - offset]++;
        }
        update();
    }
protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QColor("#65758d"));
        const QRectF plot(53, 26, qMax(1, width() - 74), qMax(1, height() - 73));
        int maximum = 1;
        for (int i = 0; i < 7; i++) maximum = qMax(maximum, qMax(success_.value(i), failure_.value(i)));
        const int steps = qMin(4, maximum);
        const int tickStep = (maximum + steps - 1) / steps;
        maximum = tickStep * steps;
        for (int i = 0; i <= steps; i++) {
            const double fraction = double(i) / steps;
            const int value = i * tickStep;
            const qreal y = plot.bottom() - plot.height() * fraction;
            p.setPen(QColor("#e7edf5"));
            p.drawLine(QPointF(plot.left(), y), QPointF(plot.right(), y));
            p.setPen(QColor("#65758d"));
            p.drawText(QRectF(0, y - 12, 44, 24), Qt::AlignRight | Qt::AlignVCenter, QString::number(value));
        }
        const qreal group = plot.width() / 7.0;
        const qreal barWidth = qMin<qreal>(28, group * .28);
        for (int i = 0; i < 7; i++) {
            const qreal center = plot.left() + (i + .5) * group;
            const auto bar = [&](int value, qreal x, const QColor &color) {
                if (value <= 0) return;
                const qreal h = plot.height() * value / maximum;
                p.setPen(Qt::NoPen);
                p.setBrush(color);
                p.drawRoundedRect(QRectF(x, plot.bottom() - h, barWidth, h), 4, 4);
                p.setPen(color.darker(125));
                p.drawText(QRectF(x - 6, qMax<qreal>(0, plot.bottom() - h - 23), barWidth + 12, 22),
                           Qt::AlignCenter, QString::number(value));
            };
            bar(success_.value(i), center - barWidth - 2, QColor("#16a477"));
            bar(failure_.value(i), center + 2, QColor("#e36972"));
            p.setPen(QColor("#65758d"));
            p.drawText(QRectF(center - group / 2, plot.bottom() + 8, group, 26),
                       Qt::AlignCenter, today_.addDays(i - 6).toString("dd/MM"));
        }
    }
private:
    QVector<int> success_ = QVector<int>(7, 0);
    QVector<int> failure_ = QVector<int>(7, 0);
    QDate today_ = QDate::currentDate();
};

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent), link_(this) {
    setWindowTitle("Smart Door | Trung tâm điều khiển V2.0");
    resize(1320, 860);
    setMinimumSize(1020, 710);
    buildUi();
    refreshPorts();
    connect(&link_, &SerialLink::lineReceived, this, &MainWindow::receiveLine);
    connect(&link_, &SerialLink::connectionChanged, this, [this](bool connected) {
        if (!connected && !demo_) {
            protocolReady_ = false; receivedState_ = false; authPending_ = false;
            pinCapability_ = false; changePending_ = false;
            clearPinFields();
            pinFeedback_->setText("Mất kết nối; kết quả đổi PIN chưa xác định nếu đang gửi.");
            setState(State::Unknown);
            feedback_->setText("Đã ngắt kết nối. Trạng thái cửa chưa xác định.");
            deviceInfo_->setText("Đã ngắt kết nối. Hãy chọn cổng để kết nối lại.");
            record("Ngắt kết nối thiết bị", "Mất kết nối");
        }
        updateUi();
    });
    connect(&link_, &SerialLink::errorOccurred, this, [this](const QString &message) {
        feedback_->setText("Serial: " + message);
        deviceInfo_->setText("Lỗi Serial: " + message);
        if (!demo_) record("Lỗi giao tiếp Serial", "Lỗi");
        updateUi();
    });
    connect(&timer_, &QTimer::timeout, this, &MainWindow::updateTick);
    timer_.start(250);
    resetSession();
    record("Chế độ mô phỏng đã sẵn sàng", "Mô phỏng");
    updateUi();
}

void MainWindow::buildUi() {
    setStyleSheet(R"CSS(
        QWidget { font-family: "Noto Sans", "DejaVu Sans", sans-serif; font-size: 14px; color: #19253d; }
        QMainWindow, QWidget#content { background: #f3f6fb; }
        QFrame#sidebar { background: #14233c; border: none; }
        QLabel#brand { font-size: 23px; font-weight: 800; color: #ffffff; }
        QLabel#brandSub { font-size: 12px; color: #91a7c7; }
        QLabel#navCaption { color: #91a7c7; font-size: 12px; font-weight: 700; }
        QPushButton#nav { text-align: left; background: transparent; color: #c4d1e4; padding: 12px 16px; border-radius: 8px; border: none; font-weight: 600; }
        QPushButton#nav:hover { background: #243955; }
        QPushButton#nav:checked { background: #315de8; color: white; }
        QFrame#sidebarBox { background: #1e304b; border-radius: 10px; }
        QLabel#sidebarText { color: #f1f5ff; font-weight: 600; }
        QLabel#sidebarMuted { color: #a9bdd9; font-size: 12px; }
        QFrame#card { background: #ffffff; border: 1px solid #e0e7f0; border-radius: 14px; }
        QLabel#pageTitle { font-size: 27px; font-weight: 800; }
        QLabel#muted { color: #66758d; font-size: 13px; }
        QLabel#sectionTitle { font-size: 17px; font-weight: 750; }
        QLabel#statValue { font-size: 31px; font-weight: 800; color: #14233c; }
        QLabel#stateText { font-size: 28px; font-weight: 800; }
        QLabel#countdown { color: #53647d; font-size: 14px; }
        QLabel#pill { background: #e8efff; color: #315de8; padding: 7px 13px; border-radius: 12px; font-weight: 700; }
        QLabel#accessFeedback { color: #53647d; font-size: 13px; }
        QPushButton { border: 1px solid #d9e2ef; border-radius: 8px; padding: 10px 13px; background: white; font-weight: 600; }
        QPushButton:hover { background: #eaf0ff; border-color: #a8b8ec; }
        QPushButton:disabled { background: #edf1f7; color: #95a3b5; border-color: #e1e7ef; }
        QPushButton#primary { background: #315de8; color: white; border: 1px solid #315de8; font-weight: 750; }
        QPushButton#primary:hover { background: #234bd0; }
        QPushButton#primary:disabled { background: #dce3f5; color: #8995b0; border-color: #dce3f5; }
        QLineEdit, QComboBox { background: white; border: 1px solid #d8e1ef; border-radius: 8px; padding: 9px 12px; min-height: 20px; }
        QLineEdit:focus, QComboBox:focus { border: 1px solid #315de8; }
        QLineEdit#pin { font-size: 21px; font-weight: 700; }
        QTableWidget { border: none; background: white; alternate-background-color: #f8faff; selection-background-color: #e6edff; selection-color: #17243b; }
        QHeaderView::section { background: #f0f4fa; color: #63718a; font-weight: 650; padding: 9px; border: none; }
        QScrollArea { border: none; background: transparent; }
        QScrollArea > QWidget > QWidget { background: transparent; }
    )CSS");
    auto *root = new QWidget;
    auto *outer = new QHBoxLayout(root); outer->setContentsMargins(0,0,0,0); outer->setSpacing(0);
    auto *sidebar = new QFrame; sidebar->setObjectName("sidebar"); sidebar->setFixedWidth(238);
    auto *side = new QVBoxLayout(sidebar); side->setContentsMargins(19,24,19,20); side->setSpacing(9);
    side->addWidget(label("SmartDoor", "brand"));
    side->addWidget(label("Hệ thống kiểm soát truy cập", "brandSub"));
    side->addSpacing(34);
    side->addWidget(label("ĐIỀU KHIỂN", "navCaption"));
    navDashboard_ = button("▦   Tổng quan", "nav");
    navHistory_ = button("≡   Lịch sử truy cập", "nav");
    navPassword_ = button("●   Quản lý mật khẩu", "nav");
    navAlerts_ = button("!   Cảnh báo bảo mật", "nav");
    navStats_ = button("▥   Thống kê", "nav");
    navSettings_ = button("⚙   Kết nối thiết bị", "nav");
    for (auto *b : {navDashboard_,navPassword_,navHistory_,navAlerts_,navStats_,navSettings_}) {
        b->setCheckable(true); side->addWidget(b);
    }
    side->addStretch();
    auto *device = new QFrame; device->setObjectName("sidebarBox");
    auto *deviceLayout = new QVBoxLayout(device); deviceLayout->setContentsMargins(14,14,14,14);
    deviceLayout->addWidget(label("Arduino Uno R3", "sidebarText"));
    connectionLabel_ = label("Chế độ mô phỏng", "sidebarMuted");
    deviceLayout->addWidget(connectionLabel_);
    deviceLayout->addWidget(label("Serial · 9600 baud", "sidebarMuted"));
    side->addWidget(device);
    side->addSpacing(6);
    side->addWidget(label("Smart Door Lock  •  V2.0", "sidebarMuted"));
    outer->addWidget(sidebar);

    auto *content = new QWidget; content->setObjectName("content");
    auto *main = new QVBoxLayout(content); main->setContentsMargins(27,24,27,20); main->setSpacing(17);
    auto *header = new QHBoxLayout;
    auto *titles = new QVBoxLayout; titles->setSpacing(4);
    pageTitle_ = label("Tổng quan hệ thống", "pageTitle");
    pageSubtitle_ = label("Giám sát trạng thái khóa và kiểm soát truy cập.", "muted");
    titles->addWidget(pageTitle_); titles->addWidget(pageSubtitle_); header->addLayout(titles,1);
    clock_ = label("", "muted"); clock_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    modeLabel_ = label("MÔ PHỎNG", "pill");
    header->addWidget(clock_); header->addSpacing(8); header->addWidget(modeLabel_);
    main->addLayout(header);
    pages_ = new QStackedWidget;
    for (QWidget *page : {buildDashboard(),buildHistory(),buildSettings(),buildPassword(),buildAlerts(),buildStatistics()}) {
        auto *scroll = new QScrollArea;
        scroll->setWidgetResizable(true); scroll->setWidget(page);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        pages_->addWidget(scroll);
    }
    main->addWidget(pages_,1);
    outer->addWidget(content,1);
    setCentralWidget(root);
    connect(navDashboard_, &QPushButton::clicked, this, [this]{switchPage(0);});
    connect(navHistory_, &QPushButton::clicked, this, [this]{switchPage(1);});
    connect(navSettings_, &QPushButton::clicked, this, [this]{switchPage(2);});
    connect(navPassword_, &QPushButton::clicked, this, [this]{switchPage(3);});
    connect(navAlerts_, &QPushButton::clicked, this, [this]{switchPage(4);});
    connect(navStats_, &QPushButton::clicked, this, [this]{switchPage(5);});
    switchPage(0);
}

QWidget *MainWindow::buildDashboard() {
    auto *page = new QWidget;
    auto *layout = new QVBoxLayout(page); layout->setContentsMargins(0,0,0,0); layout->setSpacing(15);
    auto *stats = new QHBoxLayout; stats->setSpacing(13);
    auto addStat = [&](const QString &title, const QString &hint, QLabel *&value) {
        auto *f = card(); auto *l = cardLayout(f); l->setSpacing(4);
        l->addWidget(label(title,"muted"));
        value = label("0","statValue"); l->addWidget(value);
        l->addWidget(label(hint,"muted")); stats->addWidget(f,1);
    };
    addStat("Truy cập thành công","Xác thực đúng trong phiên",grantedLabel_);
    addStat("Truy cập bị từ chối","Xác thực sai trong phiên",deniedLabel_);
    addStat("Số lần sai liên tiếp","Giới hạn: 3 lần",attemptsLabel_);
    layout->addLayout(stats);

    auto *middle = new QHBoxLayout; middle->setSpacing(15);
    auto *stateCard = card(); auto *st = cardLayout(stateCard);
    st->addWidget(label("Trạng thái khóa","sectionTitle"));
    auto *visualRow = new QHBoxLayout; visualRow->setSpacing(14);
    lockVisual_ = new LockVisual;
    visualRow->addWidget(lockVisual_,1);
    auto *stateText = new QVBoxLayout; stateText->addStretch();
    stateLabel_ = label("Đã khóa","stateText");
    stateDescription_ = label("Hệ thống đang chờ xác thực.","muted");
    remainingLabel_ = label("Tự khóa sau 5 giây","countdown");
    stateText->addWidget(stateLabel_); stateText->addWidget(stateDescription_);
    stateText->addSpacing(5); stateText->addWidget(remainingLabel_); stateText->addStretch();
    visualRow->addLayout(stateText,2); st->addLayout(visualRow,1);
    lockButton_ = button("Khóa ngay"); st->addWidget(lockButton_);
    connect(lockButton_, &QPushButton::clicked, this, &MainWindow::lockNow);
    middle->addWidget(stateCard, 5);

    auto *access = card(); auto *ac = cardLayout(access);
    ac->addWidget(label("Xác thực truy cập","sectionTitle"));
    ac->addWidget(label("Nhập mã PIN để yêu cầu mở khóa.","muted"));
    pin_ = new QLineEdit; pin_->setObjectName("pin"); pin_->setEchoMode(QLineEdit::Password);
    pin_->setPlaceholderText("Nhập mã PIN"); pin_->setMaxLength(8);
    pin_->setValidator(new QRegularExpressionValidator(QRegularExpression("[0-9]{0,8}"),pin_));
    ac->addWidget(pin_);
    submitButton_ = button("Xác thực & mở khóa","primary"); ac->addWidget(submitButton_);
    feedback_ = label("Mã PIN mô phỏng: 1234", "accessFeedback"); ac->addWidget(feedback_);
    auto *change = button("Đổi mã PIN");
    ac->addWidget(change);
    connect(change, &QPushButton::clicked, this, [this]{switchPage(3);});
    ac->addStretch();
    connect(pin_, &QLineEdit::returnPressed, this, &MainWindow::submitPin);
    connect(submitButton_, &QPushButton::clicked, this, &MainWindow::submitPin);
    middle->addWidget(access,4); layout->addLayout(middle);
    auto *log = card(); auto *ll = cardLayout(log);
    auto *head = new QHBoxLayout; head->addWidget(label("Hoạt động gần đây","sectionTitle"),1);
    auto *all = button("Xem lịch sử"); head->addWidget(all);
    connect(all,&QPushButton::clicked,this,[this]{switchPage(1);});
    ll->addLayout(head);
    recent_ = activityTable(); recent_->setMinimumHeight(165); ll->addWidget(recent_,1);
    layout->addWidget(log,1);
    return page;
}

QWidget *MainWindow::buildHistory() {
    auto *page = new QWidget; auto *layout = new QVBoxLayout(page); layout->setContentsMargins(0,0,0,0); layout->setSpacing(14);
    auto *f = card(); auto *l = cardLayout(f);
    auto *row = new QHBoxLayout; auto *title = new QVBoxLayout;
    title->addWidget(label("Nhật ký truy cập","sectionTitle"));
    historyCount_ = label("0 sự kiện","muted"); title->addWidget(historyCount_);
    row->addLayout(title,1);
    auto *exportButton = button("Xuất CSV","primary"); row->addWidget(exportButton);
    l->addLayout(row);
    auto *filters = new QHBoxLayout;
    historySearch_ = new QLineEdit; historySearch_->setPlaceholderText("Tìm sự kiện hoặc thời gian...");
    historyPeriod_ = new QComboBox;
    historyPeriod_->addItems({"Mọi thời điểm", "Hôm nay", "7 ngày gần đây"});
    historyResult_ = new QComboBox;
    historyResult_->addItems({"Mọi kết quả", "Thành công", "Từ chối", "Tạm khóa", "Đã khóa", "Mất kết nối", "Lỗi"});
    filters->addWidget(historySearch_, 1);
    filters->addWidget(historyPeriod_);
    filters->addWidget(historyResult_);
    l->addLayout(filters);
    history_ = activityTable(); history_->setMinimumHeight(340); l->addWidget(history_,1);
    databaseInfo_ = label("", "muted");
    l->addWidget(databaseInfo_);
    connect(historySearch_, &QLineEdit::textChanged, this, [this]{refreshHistory();});
    connect(historyPeriod_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this]{refreshHistory();});
    connect(historyResult_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this]{refreshHistory();});
    connect(exportButton,&QPushButton::clicked,this,&MainWindow::exportCsv);
    layout->addWidget(f,1);
    return page;
}

QWidget *MainWindow::buildSettings() {
    auto *page = new QWidget; auto *layout = new QVBoxLayout(page); layout->setContentsMargins(0,0,0,0); layout->setSpacing(14);
    auto *f = card(); auto *l = cardLayout(f);
    l->addWidget(label("Kết nối Arduino","sectionTitle"));
    l->addWidget(label("Cắm Arduino Uno bằng USB và đóng PlatformIO Serial Monitor trước khi kết nối.","muted"));
    auto *row = new QHBoxLayout;
    portBox_ = new QComboBox; portBox_->setMinimumWidth(300);
    auto *refresh = button("Quét cổng");
    row->addWidget(portBox_,1); row->addWidget(refresh);
    l->addLayout(row);
    auto *actions = new QHBoxLayout;
    connectButton_ = button("Kết nối thiết bị","primary");
    demoButton_ = button("Dùng mô phỏng");
    actions->addWidget(connectButton_); actions->addWidget(demoButton_); actions->addStretch();
    l->addLayout(actions);
    deviceInfo_ = label("Mô phỏng nội bộ · Không gửi lệnh tới thiết bị.","muted"); l->addWidget(deviceInfo_);
    connect(refresh,&QPushButton::clicked,this,&MainWindow::refreshPorts);
    connect(connectButton_,&QPushButton::clicked,this,[this] {
        if (link_.isOpen()) { link_.close(); return; }
        if (portBox_->currentData().toString().isEmpty()) {
            deviceInfo_->setText("Chưa tìm thấy cổng Serial. Kiểm tra cáp USB và quyền truy cập.");
            return;
        }
        setDemo(false);
        const QString port = portBox_->currentData().toString();
        if (link_.open(port)) {
            lastReply_ = QDateTime::currentMSecsSinceEpoch();
            deviceInfo_->setText("Đang chờ Arduino khởi động và phản hồi giao thức...");
            feedback_->setText("Đang đồng bộ trạng thái.");
            record("Kết nối " + port, "Serial");
            link_.send("HELLO");
        }
        updateUi();
    });
    connect(demoButton_,&QPushButton::clicked,this,[this]{setDemo(true);});
    layout->addWidget(f);
    auto *details = card(); auto *dl = cardLayout(details);
    dl->addWidget(label("Cấu hình phần cứng","sectionTitle"));
    for (const QString &text : {"Vi điều khiển: Arduino Uno R3 / ATmega328P",
          "Giao tiếp: USB Serial • 9600 baud • 8N1",
          "Keypad: hàng D9–D6, cột D5–D2",
          "Servo: D10 • LCD 1602 I2C: 0x27 (A4/A5)",
          "LED: đỏ D11, xanh D12 • Buzzer: D13",
          "Tự khóa: 5 giây • Khóa nhập sai: 3 lần / 30 giây"}) dl->addWidget(label(text,"muted"));
    layout->addWidget(details);
    auto *note = card(); auto *nl = cardLayout(note);
    nl->addWidget(label("Giao thức điều khiển","sectionTitle"));
    nl->addWidget(label("Nạp firmware đi kèm để hỗ trợ đổi PIN, xác thực và điều khiển. Firmware cũ hỗ trợ giám sát; nếu có giao thức SmartDoor V1 thì vẫn mở/khóa được, nhưng không bật chức năng đổi PIN.","muted"));
    nl->addWidget(label("Trạng thái là trạng thái điều khiển servo, không phải xác nhận vật lý của cửa. Mô hình không thay thế khóa bảo mật thực tế.","muted"));
    layout->addWidget(note); layout->addStretch();
    return page;
}

QWidget *MainWindow::buildPassword() {
    auto *page = new QWidget;
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(0,0,0,0);
    layout->setSpacing(15);
    auto *row = new QHBoxLayout;
    row->setSpacing(15);
    auto *form = card();
    auto *fl = cardLayout(form);
    fl->addWidget(label("Đổi mã PIN", "sectionTitle"));
    fl->addWidget(label("Xác thực PIN hiện tại để lưu PIN mới gồm 4 chữ số.", "muted"));
    auto addInput = [&](const QString &title, QLineEdit *&input) {
        fl->addWidget(label(title));
        input = new QLineEdit;
        input->setEchoMode(QLineEdit::Password);
        input->setMaxLength(4);
        input->setValidator(new QRegularExpressionValidator(QRegularExpression("[0-9]{0,4}"), input));
        input->setPlaceholderText("••••");
        fl->addWidget(input);
    };
    addInput("PIN hiện tại", pinOld_);
    addInput("PIN mới", pinNew_);
    addInput("Nhập lại PIN mới", pinConfirm_);
    auto *visible = new QCheckBox("Hiện mã PIN");
    fl->addWidget(visible);
    connect(visible, &QCheckBox::toggled, this, [this](bool enabled) {
        for (auto *field : {pinOld_, pinNew_, pinConfirm_})
            field->setEchoMode(enabled ? QLineEdit::Normal : QLineEdit::Password);
    });
    changeButton_ = button("Lưu mã PIN mới", "primary");
    fl->addWidget(changeButton_);
    pinFeedback_ = label("", "accessFeedback");
    fl->addWidget(pinFeedback_);
    fl->addStretch();
    connect(changeButton_, &QPushButton::clicked, this, &MainWindow::changePin);
    connect(pinConfirm_, &QLineEdit::returnPressed, this, &MainWindow::changePin);

    auto *info = card();
    auto *il = cardLayout(info);
    il->addWidget(label("Trạng thái bảo mật", "sectionTitle"));
    pinCapabilityLabel_ = label("", "pill");
    il->addWidget(pinCapabilityLabel_);
    il->addSpacing(10);
    il->addWidget(label("Lưu trữ", "sectionTitle"));
    il->addWidget(label("Thiết bị thật: Arduino xác thực PIN cũ và lưu PIN mới vào EEPROM. Không mở khóa khi đổi PIN.", "muted"));
    il->addWidget(label("Mô phỏng: PIN khởi tạo 1234 mỗi khi mở ứng dụng; thay đổi chỉ có hiệu lực trong phiên mô phỏng.", "muted"));
    il->addSpacing(10);
    il->addWidget(label("Giới hạn nhập sai", "sectionTitle"));
    il->addWidget(label("Nhập PIN hiện tại sai được tính vào giới hạn 3 lần của hệ thống. Khi đang mở hoặc bị khóa tạm, không thể đổi PIN.", "muted"));
    il->addStretch();
    row->addWidget(form, 6);
    row->addWidget(info, 4);
    layout->addLayout(row);
    layout->addStretch();
    return page;
}

QWidget *MainWindow::buildAlerts() {
    auto *page = new QWidget;
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(0,0,0,0);
    layout->setSpacing(15);
    auto *f = card();
    auto *l = cardLayout(f);
    l->addWidget(label("Sự kiện cần chú ý", "sectionTitle"));
    alertsCount_ = label("0 cảnh báo", "statValue");
    l->addWidget(alertsCount_);
    l->addWidget(label("Nhập sai PIN, khóa tạm và mất kết nối trong nhật ký của chế độ hiện tại.", "muted"));
    alerts_ = activityTable();
    alerts_->setMinimumHeight(340);
    l->addWidget(alerts_, 1);
    layout->addWidget(f, 1);
    return page;
}

QWidget *MainWindow::buildStatistics() {
    auto *page = new QWidget;
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(0,0,0,0);
    layout->setSpacing(15);
    auto *f = card();
    auto *l = cardLayout(f);
    l->addWidget(label("Xác thực trong 7 ngày gần nhất", "sectionTitle"));
    statsSummary_ = label("", "statValue");
    l->addWidget(statsSummary_);
    auto *legend = new QHBoxLayout;
    auto *success = label("● Thành công");
    success->setStyleSheet("color:#15966c");
    auto *failure = label("● Từ chối");
    failure->setStyleSheet("color:#cf4b59");
    legend->addWidget(success);
    legend->addWidget(failure);
    legend->addStretch();
    l->addLayout(legend);
    trend_ = new TrendChart;
    l->addWidget(trend_, 1);
    l->addWidget(label("Tổng hợp theo ngày từ tối đa 1.000 sự kiện gần nhất trong chế độ đang chọn.", "muted"));
    layout->addWidget(f, 1);
    return page;
}

void MainWindow::switchPage(int index) {
    pages_->setCurrentIndex(index);
    navDashboard_->setChecked(index==0);
    navHistory_->setChecked(index==1);
    navSettings_->setChecked(index==2);
    navPassword_->setChecked(index==3);
    navAlerts_->setChecked(index==4);
    navStats_->setChecked(index==5);
    switch(index) {
        case 0: pageTitle_->setText("Tổng quan hệ thống"); pageSubtitle_->setText("Giám sát trạng thái khóa và kiểm soát truy cập."); break;
        case 1: pageTitle_->setText("Lịch sử truy cập"); pageSubtitle_->setText("Tra cứu nhật ký và xuất báo cáo CSV."); refreshHistory(); break;
        case 2: pageTitle_->setText("Kết nối thiết bị"); pageSubtitle_->setText("Thiết lập giao tiếp giữa Qt và Arduino Uno."); break;
        case 3: pageTitle_->setText("Quản lý mật khẩu"); pageSubtitle_->setText("Đổi mã PIN trực tiếp, đồng bộ với Arduino."); break;
        case 4: pageTitle_->setText("Cảnh báo bảo mật"); pageSubtitle_->setText("Theo dõi truy cập bị từ chối và sự cố thiết bị."); break;
        case 5: pageTitle_->setText("Thống kê truy cập"); pageSubtitle_->setText("Phân tích hoạt động xác thực từ nhật ký."); refreshLogs(); break;
    }
}

void MainWindow::refreshPorts() {
    const QString previous = portBox_->currentData().toString();
    portBox_->clear();
    for (const auto &port : QSerialPortInfo::availablePorts()) {
        QString location = port.systemLocation();
        portBox_->addItem(location + (port.description().isEmpty() ? "" : "  ·  " + port.description()),location);
    }
    const int i = portBox_->findData(previous);
    if (i>=0) portBox_->setCurrentIndex(i);
}

void MainWindow::setDemo(bool demo) {
    if (demo_ == demo && (!demo || !link_.isOpen())) return;
    demo_ = demo;
    link_.close();
    resetSession();
    setState(demo ? State::Locked : State::Unknown);
    feedback_->setText(demo ? "Mô phỏng nội bộ; dùng PIN của phiên." : "Chưa đồng bộ với thiết bị.");
    deviceInfo_->setText(demo ? "Mô phỏng nội bộ · Không gửi lệnh tới thiết bị." : "Đang kết nối thiết bị.");
    if (demo) record("Chế độ mô phỏng đã sẵn sàng","Mô phỏng");
    updateUi();
}

void MainWindow::resetSession() {
    granted_ = denied_ = attempts_ = 0;
    protocolReady_ = receivedState_ = authPending_ = false;
    pinCapability_ = changePending_ = false;
    lastReply_ = 0; deadline_ = 0; pin_->clear();
    clearPinFields();
    pinFeedback_->clear();
    events_ = store_.load(demo_);
    refreshLogs();
}

void MainWindow::setState(State state, int seconds) {
    state_ = state;
    deadline_ = seconds > 0 ? QDateTime::currentMSecsSinceEpoch() + seconds*1000LL : 0;
}
int MainWindow::remainingSeconds() const {
    return deadline_ ? int(qMax<qint64>(0,(deadline_ - QDateTime::currentMSecsSinceEpoch()+999)/1000)) : 0;
}
bool MainWindow::canControl() const {
    return demo_ || (link_.isOpen() && protocolReady_ && receivedState_);
}
void MainWindow::updateUi() {
    clock_->setText(QDateTime::currentDateTime().toString("dd/MM/yyyy  HH:mm:ss"));
    modeLabel_->setText(demo_ ? "MÔ PHỎNG" : (link_.isOpen() ? "USB SERIAL" : "NGẮT KẾT NỐI"));
    connectionLabel_->setText(demo_ ? "Mô phỏng nội bộ" : (link_.isOpen() ? (protocolReady_ ? "Thiết bị đã kết nối" : "Đang giám sát Serial") : "Chưa kết nối"));
    connectButton_->setText(link_.isOpen() ? "Ngắt kết nối" : "Kết nối thiết bị");
    portBox_->setEnabled(!link_.isOpen());
    demoButton_->setEnabled(!demo_);
    grantedLabel_->setText(QString::number(granted_));
    deniedLabel_->setText(QString::number(denied_));
    attemptsLabel_->setText(QString::number(attempts_) + "/3");
    QString title, desc, remaining;
    QColor color("#315de8");
    switch(state_) {
        case State::Unknown: title="Chưa xác định"; desc="Đang chờ trạng thái từ Arduino."; color=QColor("#8491a4"); break;
        case State::Locked: title="Đã khóa"; desc="Sẵn sàng xác thực mã PIN."; break;
        case State::Unlocked: title="Đã mở khóa"; desc="Yêu cầu mở khóa thành công."; color=QColor("#15966c");
            remaining=deadline_ ? QString("Tự khóa sau %1 giây").arg(remainingSeconds()) : "Chờ Arduino tự khóa"; break;
        case State::Denied: title="Từ chối truy cập"; desc="Mã PIN không chính xác."; color=QColor("#df7846"); break;
        case State::Blocked: title="Tạm thời bị khóa"; desc="Đã vượt quá giới hạn nhập sai."; color=QColor("#cf4b59");
            remaining=deadline_ ? QString("Thử lại sau %1 giây").arg(remainingSeconds()) : "Chờ Arduino mở lại"; break;
    }
    stateLabel_->setText(title);
    stateLabel_->setStyleSheet("color:" + color.name() + ";");
    stateDescription_->setText(desc);
    remainingLabel_->setText(remaining.isEmpty() ? "Trạng thái lệnh điều khiển" : remaining);
    lockVisual_->change(state_==State::Unlocked,color,state_!=State::Unknown);
    const bool allow = canControl() && state_==State::Locked && !authPending_ && !changePending_;
    pin_->setEnabled(allow); submitButton_->setEnabled(allow);
    const bool allowChange = allow && (demo_ || pinCapability_);
    for (auto *field : {pinOld_, pinNew_, pinConfirm_}) field->setEnabled(allowChange);
    changeButton_->setEnabled(allowChange);
    QString capability;
    if (demo_) capability = "Mô phỏng";
    else if (!link_.isOpen()) capability = "Chưa kết nối Arduino";
    else if (!pinCapability_) capability = "Cần firmware hỗ trợ đổi PIN";
    else if (state_ != State::Locked) capability = "Chờ trạng thái đã khóa";
    else if (changePending_) capability = "Đang chờ Arduino xác nhận";
    else capability = "Đổi PIN qua Arduino";
    pinCapabilityLabel_->setText(capability);
    lockButton_->setEnabled(canControl() && state_==State::Unlocked);
}

void MainWindow::updateTick() {
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (demo_ && deadline_ && now >= deadline_) {
        if (state_==State::Unlocked) { setState(State::Locked); record("Tự động đóng khóa","Đã khóa"); feedback_->setText("Cửa đã tự động khóa."); }
        else if (state_==State::Denied) { setState(State::Locked); feedback_->setText("Có thể thử lại mã PIN."); }
        else if (state_==State::Blocked) { attempts_=0; setState(State::Locked); record("Hết thời gian khóa tạm","Sẵn sàng"); feedback_->setText("Hệ thống đã cho phép nhập lại."); }
    }
    if (!demo_ && link_.isOpen() && ++pollTick_ >= 4) {
        pollTick_=0;
        if (lastReply_ && now-lastReply_ > 4000 && protocolReady_) {
            protocolReady_=false; receivedState_=false; authPending_=false;
            pinCapability_=false; changePending_=false;
            clearPinFields();
            pinFeedback_->setText("Mất phản hồi; nếu đã gửi lệnh, hãy kiểm tra PIN mới.");
            record("Mất phản hồi trạng thái", "Mất kết nối");
            setState(State::Unknown);
            feedback_->setText("Mất phản hồi trạng thái từ Arduino.");
        }
        if (!protocolReady_) link_.send("HELLO");
        if (protocolReady_) link_.send("STATUS");
        if (!protocolReady_ && now-lastReply_>3500) deviceInfo_->setText("Chưa xác nhận giao thức V1. Có thể dùng firmware cũ để giám sát; cần firmware đi kèm để điều khiển.");
    }
    if (changePending_ && now >= changeDeadline_) {
        changePending_ = false;
        pinFeedback_->setText("Chưa nhận kết quả. Không tự gửi lại; thử xác thực bằng PIN mới.");
        record("Không nhận xác nhận đổi PIN", "Lỗi");
        if (!demo_) link_.send("STATUS");
    }
    if (authPending_ && now >= authDeadline_) {
        authPending_=false;
        feedback_->setText("Chưa nhận kết quả xác thực. Kiểm tra kết nối.");
        if (!demo_) link_.send("STATUS");
    }
    updateUi();
}

void MainWindow::submitPin() {
    if (!canControl() || state_!=State::Locked || authPending_ || changePending_) return;
    const QString value=pin_->text();
    if (value.isEmpty()) { feedback_->setText("Vui lòng nhập mã PIN."); return; }
    pin_->clear();
    if (demo_) {
        if (value == demoPin_) demoUnlock(); else demoReject();
    } else {
        authPending_=true;
        authDeadline_=QDateTime::currentMSecsSinceEpoch()+3500;
        feedback_->setText("Arduino đang xác thực...");
        link_.send("AUTH:"+value);
    }
    updateUi();
}
void MainWindow::demoUnlock() {
    granted_++; attempts_=0; setState(State::Unlocked,5);
    feedback_->setText("Mã PIN chính xác. Đã mở khóa.");
    record("Xác thực mã PIN","Thành công");
}
void MainWindow::demoReject(const QString &event) {
    denied_++; attempts_++;
    record(event,"Từ chối");
    if (attempts_>=3) {
        setState(State::Blocked,30); record("Vượt giới hạn nhập sai","Tạm khóa");
        feedback_->setText("Nhập sai 3 lần. Chờ 30 giây.");
    } else {
        setState(State::Denied,2); feedback_->setText("Mã PIN không đúng.");
    }
}
void MainWindow::clearPinFields() {
    pinOld_->clear();
    pinNew_->clear();
    pinConfirm_->clear();
}

void MainWindow::changePin() {
    if (!canControl() || state_ != State::Locked || authPending_ || changePending_
        || (!demo_ && !pinCapability_)) return;
    const QString oldPin = pinOld_->text();
    const QString newPin = pinNew_->text();
    if (oldPin.size() != 4 || newPin.size() != 4) {
        pinFeedback_->setText("Mỗi mã PIN phải có đúng 4 chữ số.");
        return;
    }
    if (newPin != pinConfirm_->text()) {
        pinFeedback_->setText("Hai mã PIN mới không khớp.");
        pinConfirm_->clear();
        return;
    }
    if (oldPin == newPin) {
        pinFeedback_->setText("PIN mới phải khác PIN hiện tại.");
        return;
    }
    clearPinFields();
    if (demo_) {
        if (oldPin == demoPin_) {
            demoPin_ = newPin;
            attempts_ = 0;
            record("Đổi mã PIN", "Thành công");
            pinFeedback_->setText("Đã đổi mã PIN mô phỏng.");
            feedback_->setText("PIN mô phỏng đã thay đổi.");
        } else {
            demoReject("Xác thực PIN khi đổi");
            pinFeedback_->setText("PIN hiện tại không đúng; đã tăng bộ đếm nhập sai.");
        }
    } else {
        changePending_ = true;
        changeDeadline_ = QDateTime::currentMSecsSinceEpoch() + 4000;
        pinFeedback_->setText("Đang chờ Arduino xác thực và lưu EEPROM...");
        link_.send("CHANGE_PIN:" + oldPin + ":" + newPin);
    }
    updateUi();
}

void MainWindow::lockNow() {
    if (!canControl() || state_!=State::Unlocked) return;
    if (demo_) {
        setState(State::Locked); record("Yêu cầu khóa cửa","Đã khóa"); feedback_->setText("Đã khóa cửa.");
    } else { link_.send("LOCK"); }
    updateUi();
}

void MainWindow::receiveLine(const QString &line) {
    if (demo_) return;
    const qint64 now=QDateTime::currentMSecsSinceEpoch();
    if (line=="SMARTDOOR:1") {
        protocolReady_=true; lastReply_=now;
        deviceInfo_->setText("Giao thức SmartDoor V1 đã kết nối. Có thể giám sát và điều khiển.");
        link_.send("STATUS");
    } else if (line=="CAPS:PIN_CHANGE") {
        pinCapability_=true;
        lastReply_=now;
        deviceInfo_->setText("Đã kết nối · hỗ trợ đổi PIN và lưu EEPROM.");
    } else if (line.startsWith("STATE:")) {
        const auto parts=line.split(':');
        if (parts.size()==4) {
            bool okA=false,okT=false;
            const int a=parts[2].toInt(&okA),sec=parts[3].toInt(&okT);
            if (!okA || !okT || a<0 || a>3 || sec<0 || sec>30) return;
            State s=State::Unknown;
            if(parts[1]=="LOCKED") s=State::Locked;
            else if(parts[1]=="UNLOCKED") s=State::Unlocked;
            else if(parts[1]=="DENIED") s=State::Denied;
            else if(parts[1]=="BLOCKED") s=State::Blocked;
            if(s==State::Unknown) return;
            receivedState_=true; lastReply_=now; attempts_=a; setState(s,sec);
        }
    } else if (line=="SYSTEM_READY") {
        protocolReady_=false; receivedState_=false; pinCapability_=false;
        if(changePending_) pinFeedback_->setText("Arduino đã khởi động lại; hãy kiểm tra PIN mới.");
        changePending_=false;
        authPending_=false;
        attempts_=0;
        record("Arduino đã sẵn sàng","Hệ thống");
        link_.send("HELLO");
    } else if (line=="ACCESS_GRANTED") {
        granted_++; attempts_=0; authPending_=false;
        setState(State::Unlocked,5);
        feedback_->setText("Xác thực thành công.");
        record("Xác thực mã PIN","Thành công");
    } else if (line.startsWith("ACCESS_DENIED:")) {
        bool ok=false; const int n=line.section(':',1).toInt(&ok);
        if(!ok || n<1 || n>3) return;
        denied_++; attempts_=n; authPending_=false;
        setState(State::Denied,2); feedback_->setText("Mã PIN không đúng.");
        record(changePending_ ? "Xác thực PIN khi đổi" : "Xác thực mã PIN","Từ chối");
    } else if (line=="DOOR_UNLOCKED") { setState(State::Unlocked,5); }
    else if (line=="DOOR_LOCKED") { setState(State::Locked); }
    else if (line=="AUTO_LOCKED") { record("Tự động đóng khóa","Đã khóa"); feedback_->setText("Cửa đã tự động khóa."); }
    else if (line=="MANUAL_LOCKED") { record("Yêu cầu khóa cửa","Đã khóa"); feedback_->setText("Đã khóa cửa."); }
    else if (line=="SYSTEM_BLOCKED") {
        attempts_=3; authPending_=false; setState(State::Blocked,30);
        feedback_->setText("Nhập sai 3 lần. Chờ 30 giây.");
        record("Vượt giới hạn nhập sai","Tạm khóa");
    } else if (line=="SYSTEM_UNBLOCKED") {
        attempts_=0; setState(State::Locked);
        record("Hết thời gian khóa tạm","Sẵn sàng");
        feedback_->setText("Hệ thống đã cho phép nhập lại.");
    } else if (line=="PIN_CHANGED") {
        changePending_=false;
        attempts_=0;
        pinFeedback_->setText("Arduino xác nhận đã lưu mã PIN mới.");
        feedback_->setText("Mã PIN đã được cập nhật.");
        record("Đổi mã PIN", "Thành công");
    } else if (line=="PIN_CHANGE_DENIED") {
        changePending_=false;
        pinFeedback_->setText("PIN hiện tại không đúng. Đã tăng bộ đếm nhập sai.");
    } else if (line=="PIN_CHANGE_INVALID" || line=="PIN_MISMATCH") {
        changePending_=false;
        pinFeedback_->setText("Không đổi được PIN: dữ liệu không hợp lệ hoặc xác nhận sai.");
        record("Đổi mã PIN không thành công", "Từ chối");
    } else if (line=="COMMAND_BUSY") {
        if(changePending_) pinFeedback_->setText("Arduino đang bận hoặc đang bị khóa tạm.");
        changePending_=false;
        authPending_=false; feedback_->setText("Arduino đang xử lý hoặc tạm khóa. Hãy thử lại sau.");
    } else if (line=="COMMAND_INVALID") {
        if(changePending_) pinFeedback_->setText("Firmware không nhận lệnh đổi PIN.");
        changePending_=false;
        authPending_=false; feedback_->setText("Lệnh không hợp lệ.");
    }
    updateUi();
}

void MainWindow::refreshHistory() {
    history_->setUpdatesEnabled(false);
    history_->setRowCount(0);
    const QString search = historySearch_->text().trimmed();
    const QDate today = QDate::currentDate();
    for (const auto &event : events_) {
        const QDate date = event.time.toLocalTime().date();
        if (historyPeriod_->currentIndex() == 1 && date != today) continue;
        if (historyPeriod_->currentIndex() == 2 && (date < today.addDays(-6) || date > today)) continue;
        if (historyResult_->currentIndex() != 0 && event.result != historyResult_->currentText()) continue;
        const QString line = event.time.toLocalTime().toString("dd/MM/yyyy HH:mm:ss") + " " +
                             event.event + " " + event.result;
        if (!search.isEmpty() && !line.contains(search, Qt::CaseInsensitive)) continue;
        appendRow(history_, event);
    }
    history_->setUpdatesEnabled(true);
    historyCount_->setText(QString("%1 / %2 sự kiện · %3")
                           .arg(history_->rowCount()).arg(events_.size())
                           .arg(demo_ ? "Mô phỏng" : "Thiết bị thật"));
}

void MainWindow::refreshLogs() {
    recent_->setUpdatesEnabled(false);
    recent_->setRowCount(0);
    alerts_->setUpdatesEnabled(false);
    alerts_->setRowCount(0);
    int succeeded = 0, failed = 0;
    const QDate today = QDate::currentDate();
    for (const auto &event : events_) {
        if (recent_->rowCount() < 5) appendRow(recent_, event);
        if (isAlert(event)) appendRow(alerts_, event);
        const int offset = int(event.time.toLocalTime().date().daysTo(today));
        if (offset >= 0 && offset < 7 && event.event.startsWith("Xác thực")) {
            if (event.result == "Thành công") succeeded++;
            else if (event.result == "Từ chối") failed++;
        }
    }
    recent_->setUpdatesEnabled(true);
    alerts_->setUpdatesEnabled(true);
    alertsCount_->setText(QString("%1 cảnh báo").arg(alerts_->rowCount()));
    statsSummary_->setText(QString("%1 thành công  ·  %2 từ chối").arg(succeeded).arg(failed));
    trend_->setEvents(events_);
    databaseInfo_->setText(store_.available()
        ? "SQLite · 1.000 sự kiện gần nhất · Xuất CSV theo bộ lọc đang chọn"
        : "Không lưu được SQLite; nhật ký mới chỉ nằm trong phiên. " + store_.error());
    refreshHistory();
}

void MainWindow::record(const QString &event,const QString &result) {
    const EventRecord item{QDateTime::currentDateTimeUtc(), event, result};
    store_.append(demo_, item);
    events_.prepend(item);
    while(events_.size() > 1000) events_.removeLast();
    refreshLogs();
}

void MainWindow::exportCsv() {
    const QString path=QFileDialog::getSaveFileName(this,"Xuất nhật ký","smartdoor-history.csv","CSV (*.csv)");
    if(path.isEmpty()) return;
    QFile file(path);
    if(!file.open(QIODevice::WriteOnly|QIODevice::Truncate)) {
        QMessageBox::warning(this,"Không thể xuất",file.errorString()); return;
    }
    QByteArray data="\xEF\xBB\xBF";
    data += QString("Thời gian,Sự kiện,Kết quả,Chế độ\r\n").toUtf8();
    for(int r=0;r<history_->rowCount();r++) {
        QStringList fields;
        for(int c=0;c<3;c++) fields<<csvField(history_->item(r,c)->text());
        fields<<csvField(demo_?"Mô phỏng":"Thiết bị thật");
        data+=(fields.join(',')+"\r\n").toUtf8();
    }
    if(file.write(data)!=data.size()) QMessageBox::warning(this,"Không thể xuất",file.errorString());
    else QMessageBox::information(this,"Xuất thành công","Đã lưu nhật ký CSV.");
}
