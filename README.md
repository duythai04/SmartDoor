# SmartDoor Qt Pro — Arduino Uno + Qt C++ V2.0

Phiên bản nâng cấp từ bộ SmartDoorQt đã cung cấp trước đó. Giữ dashboard, sơ đồ chân và giao tiếp 9600 baud; firmware lấy từ SmartDoorV2 đã có EEPROM, Keypad và icons. Không ghi đè thư mục dự án trên máy bạn.

## Các chức năng

| Màn hình | Chức năng |
|---|---|
| Tổng quan | Trạng thái lệnh servo, xác thực PIN, khóa ngay, lượt đúng/sai trong phiên, 5 sự kiện gần nhất |
| Quản lý mật khẩu | Nhập PIN cũ, PIN mới, xác nhận; hiện/ẩn PIN; đổi qua Arduino và lưu EEPROM |
| Lịch sử truy cập | Lưu bằng SQLite, tìm kiếm, lọc hôm nay/7 ngày, lọc kết quả, xuất CSV theo bộ lọc |
| Cảnh báo bảo mật | Nhật ký nhập sai, khóa tạm, mất kết nối và lỗi Serial |
| Thống kê | Biểu đồ xác thực thành công/từ chối 7 ngày từ 1.000 sự kiện gần nhất |
| Kết nối thiết bị | USB Serial, quét cổng, mô phỏng riêng, thông báo khả năng đổi PIN |

## 1. Chạy ứng dụng desktop

Giải nén SmartDoorQtPro.zip, mở thư mục SmartDoorQtPro bằng VS Code. Đóng ứng dụng Qt cũ để tránh tranh chấp cổng USB.

Cài thư viện (Ubuntu):

    sudo apt update
    sudo apt install cmake build-essential qt6-base-dev qt6-serialport-dev libqt6sql6-sqlite

Tại thư mục SmartDoorQtPro:

    cmake -S desktop -B build
    cmake --build build -j$(nproc)
    ./build/SmartDoor

Hoặc mở desktop/CMakeLists.txt bằng Qt Creator và chạy. Có file SmartDoor.pro cho qmake; Qt 5.15 cũng được khai báo hỗ trợ, nhưng cần Qt SQL, SerialPort và driver QSQLITE tương ứng.

## 2. Nạp firmware

Vẫn dùng sơ đồ chân đã kiểm tra. Đóng Qt hoặc ngắt kết nối USB Serial; đóng PlatformIO Serial Monitor trước khi nạp.

    cd firmware
    pio run
    pio device list
    pio run -t upload
    cd ..

LCD I2C 0x27, SDA A4, SCL A5. Keypad R1..R4 → D9,D8,D7,D6; C1..C4 → D5,D4,D3,D2. Servo D10; LED đỏ D11, xanh D12; buzzer D13. Servo nên dùng nguồn 5V riêng đủ dòng và nối chung GND khi có tải. Buzzer mặc định chủ động; thay ACTIVE_BUZZER thành false nếu là buzzer thụ động.

Firmware mới nhận PIN đã lưu từ SmartDoorV2 nếu EEPROM còn hợp lệ, không cố tình ghi đè. PIN mặc định lần đầu nếu EEPROM không hợp lệ là 1234. Không công khai hoặc lưu PIN vào lịch sử.

Mở Qt → Kết nối thiết bị → chọn cổng thực tế, ví dụ /dev/ttyUSB0 → Kết nối.
Nếu báo Permission denied trên Linux, kiểm tra groups; nếu chưa có dialout, chạy:
    
    sudo usermod -aG dialout "$USER"

Đăng xuất/đăng nhập lại. Không chạy Qt bằng sudo.

Firmware cũ có giao thức V1 vẫn mở/khóa và ghi log được, nhưng Qt chỉ cho đổi PIN thật sau khi nhận CAPS:PIN_CHANGE và trạng thái đã khóa.

## 3. Kiểm thử từng chức năng

### Mô phỏng

Mở Qt (mặc định mô phỏng). Vào Quản lý mật khẩu, nhập PIN cũ 1234, PIN mới 4321, xác nhận 4321. Sau đó về Tổng quan và dùng 4321 mở khóa; thử PIN sai. Mã PIN mô phỏng thay đổi chỉ trong lần chạy ứng dụng này, không tác động Arduino.

Thử sai 3 lần, chờ 2 giây giữa các lần; kiểm tra 30 giây khóa tạm và cảnh báo. Vào Lịch sử lọc theo kết quả Từ chối; xuất CSV. Vào Thống kê xem biểu đồ 7 ngày. Đóng ứng dụng rồi mở lại, lịch sử SQLite vẫn còn, trong khi PIN mô phỏng trở về 1234.

### Thiết bị thật

Kết nối sau khi nạp firmware mới. Khi đang khóa, đổi PIN từ Qt. Arduino tự xác thực PIN cũ, giữ servo ở vị trí khóa và chỉ gửi PIN_CHANGED nếu cập nhật thành công. Kiểm tra PIN mới trên Keypad và Qt. Ngắt nguồn/cấp lại, thử PIN mới để xác nhận EEPROM.

Thử đổi PIN khi đang mở, khi bị tạm khóa, hoặc khi nhập PIN hiện tại sai. Các lần sai tính chung với Keypad; chương trình không gửi lệnh mở bỏ qua xác thực.

Đổi PIN bằng Keypad vẫn hoạt động: mở khóa với PIN hiện tại + #, nhấn A trong 5 giây, nhập PIN mới + #, nhập lại PIN mới + #. B hủy và khóa.

## 4. SQLite

File smartdoor.sqlite được tạo tự động trong thư mục AppDataLocation của Qt cho ứng dụng Smart Door. Bảng events lưu thời gian UTC, chế độ, tên sự kiện và kết quả. Không lưu mật khẩu. Trình bày thời gian địa phương.

Mỗi chế độ mô phỏng/thiết bị thật tải tối đa 1.000 sự kiện mới nhất; dữ liệu cũ hơn vẫn nằm trong SQLite. Nếu thiếu driver QSQLITE hoặc có lỗi lưu trữ, màn hình Lịch sử hiển thị thông báo và dữ liệu mới chỉ được giữ trong phiên. Lịch sử chỉ ghi sự kiện Qt nhận được khi đang chạy/kết nối; không truy hồi những lần mở cửa khi máy tính không kết nối. Không có dữ liệu lịch sử từ phiên Qt V1 trước đây (V1 chỉ dùng RAM).

## 5. Giao thức

- HELLO → SMARTDOOR:1 + CAPS:PIN_CHANGE.
- STATUS → STATE:<state>:<failedAttempts>:<seconds>.
- AUTH:<PIN> → kết quả xác thực và trạng thái.
- LOCK → khóa khi đang mở.
- CHANGE_PIN:<PIN cũ>:<PIN mới> → PIN_CHANGED / PIN_CHANGE_DENIED / PIN_CHANGE_INVALID / COMMAND_BUSY + trạng thái.

Lệnh kết thúc bởi LF; Arduino giới hạn độ dài và xóa bộ đệm sau khi xử lý. PIN_CHANGED cũng được gửi khi đổi PIN bằng Keypad.

## 6. Kiểm thử và giới hạn

    cd firmware
    bash tests/host/run.sh

Kiểm thử mock đã PASS cho xác thực, phím, tự khóa, đổi PIN từ Keypad, đọc lại EEPROM, đổi PIN từ Serial khi đang khóa, dùng PIN mới để mở, giới hạn nhập sai dùng chung, từ chối đổi PIN khi hệ thống bị khóa tạm/đang mở, và lệnh lỗi. Không phải kiểm thử trên AVR hoặc mạch thật.

Qt desktop chưa thể được biên dịch/chạy trong môi trường tạo gói vì không có Qt SDK/headers và CMake. Cần biên dịch trên Ubuntu của bạn.

Đây là mô hình học tập. PIN truyền qua USB và được lưu EEPROM không mã hóa. Bộ đếm sai mất khi reset. EEPROM hỏng/ghi dở có thể trở về PIN mặc định. Nhật ký không có dữ liệu nhận diện người dùng, chưa quản lý nhiều tài khoản, chưa có cảm biến xác nhận cửa/chốt thật. Chỉ mở khóa bằng PIN hợp lệ. Không triển khai như khóa bảo mật thực tế.
