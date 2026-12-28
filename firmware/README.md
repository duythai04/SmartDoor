# Smart Door Lock V2

Phiên bản viết lại từ đoạn ArduinoTech được cung cấp, sử dụng sơ đồ chân đã thử trên mô hình của bạn. SafeState và icons được triển khai mới vì bản nguồn tương ứng không được cung cấp.

## Chân kết nối

| Thiết bị | Arduino Uno |
|---|---|
| Keypad R1, R2, R3, R4 | D9, D8, D7, D6 |
| Keypad C1, C2, C3, C4 | D5, D4, D3, D2 |
| Servo signal | D10 |
| LED đỏ | D11 qua điện trở 220Ω |
| LED xanh | D12 qua điện trở 220Ω |
| Buzzer | D13 |
| LCD I2C SDA, SCL | A4, A5 |
| LCD I2C | 0x27, 16×2 |

LCD dùng 5V/GND. Nên cấp servo 5V riêng đủ dòng khi chịu tải, nối chung GND. Không nối trực tiếp nguồn pin 2S vào servo. Buzzer chủ động loại dòng thấp được chọn mặc định. Nếu dùng buzzer thụ động, đổi ACTIVE_BUZZER thành false trong src/main.cpp; nếu dòng vượt khả năng chân Uno, dùng transistor điều khiển. Góc servo mặc định 0° khóa và 90° mở; hiệu chỉnh khi servo chưa gắn chốt.

## Chạy PlatformIO

Giải nén, mở thư mục SmartDoorV2 trong VS Code/PlatformIO. Đây là dự án độc lập; không cần sửa hoặc ghi đè mã cũ.

    pio run
    pio device list
    pio run -t upload
    pio device monitor -b 9600

Nếu PlatformIO không tự nhận đúng cổng, thêm --upload-port /dev/ttyUSB0 theo kết quả device list. Đóng Serial Monitor hoặc Qt trước khi nạp.

Các file header nằm trong include/, các file .cpp nằm trong src/. Linux phân biệt chữ hoa/chữ thường: tên file chính xác là safestate.h, safestate.cpp, icons.h và icons.cpp.

## Sử dụng

- PIN mặc định lần đầu: 1234. Nếu EEPROM đã có PIN hợp lệ của V2, sử dụng PIN đã lưu.
- Nhập PIN, nhấn # để xác nhận. * xóa toàn bộ, D xóa ký tự cuối.
- Mở khóa thành công: servo quay, LED xanh bật, buzzer phát tiếng ngắn, LCD hiện biểu tượng mở. Tự khóa sau 5 giây hoặc nhấn #.
- Đổi PIN: mở bằng PIN hiện tại, trong 5 giây nhấn A. Nhập PIN mới gồm 4 chữ số, nhấn #; nhập lại và nhấn #. Ví dụ: 1234# A 4321# 4321#. Sau khi đổi, cửa tự khóa.
- B hủy đổi PIN và khóa cửa. Mỗi bước nhập PIN mới/nhập lại có tối đa 30 giây, quá hạn thì khóa cửa.
- Nhập sai: bốn nhịp buzzer, LED đỏ nhấp nháy; đợi 2 giây trước lần tiếp theo. Sai 3 lần liên tiếp: khóa tạm 30 giây.
- PIN mới được lưu trong EEPROM. Rút nguồn và cấp lại vẫn dùng PIN mới.

## Dashboard Qt

Giữ nguyên giao thức SmartDoor V1: Serial 9600 baud; HELLO, STATUS, AUTH:<PIN>, LOCK. Qt nhận sự kiện ACCESS_GRANTED, ACCESS_DENIED:n, DOOR_UNLOCKED, DOOR_LOCKED, AUTO_LOCKED, MANUAL_LOCKED, SYSTEM_BLOCKED, SYSTEM_UNBLOCKED và STATE.

Đóng Serial Monitor trước khi kết nối Qt. Nhập PIN thật đã lưu trên firmware từ Qt; mã PIN 1234 trong chế độ mô phỏng của Qt không thay đổi. Do phiên bản Qt trước chưa hiển thị sự kiện PIN_CHANGED/PIN_MISMATCH riêng, đổi PIN được thực hiện trên Keypad, kết quả hiển thị LCD.

## Kiểm tra

    bash tests/host/run.sh

Test C++ mock đã vượt qua giao thức Serial, Keypad, tự khóa, thay PIN, mô phỏng đọc lại EEPROM, không lưu khi xác nhận sai, hủy đổi PIN, lockout, lệnh không hợp lệ và timeout đổi PIN. Chưa biên dịch AVR bằng PlatformIO hoặc kiểm thử phần cứng trong môi trường tạo gói.

## Giới hạn

Đây là mô hình đồ án: PIN truyền qua cổng USB dạng văn bản, lưu EEPROM không mã hóa; dữ liệu EEPROM không hợp lệ sẽ trở về PIN mặc định 1234. Bộ đếm nhập sai chỉ nằm trong RAM và reset khi Arduino khởi động lại. Không dùng để bảo vệ cửa thật; chưa có cảm biến xác nhận chốt/cửa.
