# Giao diện Web Trạm Sạc Pin 18650 Hybrid NLMT + Lưới 5V trên Node-RED

Thư mục này chứa giao diện Web và Node-RED Flow được thiết kế theo chuẩn **UI/UX Pro Max** cho hệ thống trạm sạc pin 18650 2 khay dùng **Tấm pin NLMT + Adapter 5V ghép qua Diode (OR-ing Diode)** và **ESP32 + INA3221 + DS18B20**.

## Thành phần trong thư mục
- [dashboard.html](file:///c:/Users/PC/Downloads/Changer_station-main/Changer_station-main/nodered/dashboard.html): Giao diện Web Dashboard đầy đủ (Dark Tech Glassmorphism, sơ đồ luồng năng lượng Diode D1/D2 trực quan, biểu đồ real-time, điều khiển khay sạc, nhật ký sự kiện, xuất CSV).
- [flows.json](file:///c:/Users/PC/Downloads/Changer_station-main/Changer_station-main/nodered/flows.json): File Flow để import trực tiếp vào Node-RED (**không cần cài thêm node/palette ngoài**).
- [sync-flow.js](file:///c:/Users/PC/Downloads/Changer_station-main/Changer_station-main/nodered/sync-flow.js): Script Node.js đóng gói lại `dashboard.html` vào `flows.json` mỗi khi bạn chỉnh sửa HTML.

---

## Bước 1: Cấu hình & Nạp Firmware cho ESP32
Mở [Config.h](file:///c:/Users/PC/Downloads/Changer_station-main/Changer_station-main/include/Config.h):
1. Kiểm tra lại tên và mật khẩu Wi-Fi tại `WIFI_SSID` / `WIFI_PASSWORD`.
2. Sửa `MQTT_BROKER` thành **địa chỉ IP của máy tính chạy Mosquitto / Node-RED** (ví dụ `"192.168.1.100"`).
   - Các topic mặc định:
     - Telemetry (ESP32 gửi lên mỗi 1 giây): `charger/station/telemetry`
     - Control (Node-RED gửi xuống ESP32): `charger/station/control`
     - Trạng thái kết nối (Last Will): `charger/station/lwt`
3. Biên dịch và nạp code bằng PlatformIO (`pio run -t upload`).

> **Lưu ý:** Nếu bạn chưa muốn cài MQTT Broker ngay, vẫn có thể dùng chế độ **HTTP Polling** (Node-RED tự gọi `http://<IP_ESP32>/api/status` mỗi 1 giây).

---

## Bước 2: Cài đặt Mosquitto MQTT Broker trên Windows (Khuyên dùng)
Nếu chọn chế độ MQTT real-time:
1. Tải và cài đặt **Eclipse Mosquitto** cho Windows (hoặc chạy bằng Docker).
2. Mở file `mosquitto.conf` (thường ở `C:\Program Files\mosquitto\mosquitto.conf`) và thêm 2 dòng sau để ESP32 trong mạng LAN kết nối được:
   ```conf
   listener 1883 0.0.0.0
   allow_anonymous true
   ```
3. Khởi động lại dịch vụ Mosquitto (Services -> `Mosquitto Broker` -> Restart) và mở port `1883` trong Windows Firewall nếu cần.

---

## Bước 3: Import Flow vào Node-RED
1. Khởi động Node-RED trong terminal:
   ```powershell
   node-red
   ```
2. Mở trình duyệt truy cập trình soạn thảo Node-RED: `http://localhost:1880`
3. Nhấn biểu tượng Menu góc trên bên phải -> **Import** -> **select a file to import** -> chọn file `nodered/flows.json`.
4. Nếu MQTT Broker nằm trên máy khác `127.0.0.1`, nhấp đúp vào một node MQTT (ví dụ `MQTT Telemetry`) và sửa địa chỉ `Server` trong `Local MQTT Broker`.
5. Nhấn nút **Deploy** (góc trên bên phải).

---

## Bước 4: Mở giao diện Web giám sát
Truy cập địa chỉ:
```
http://localhost:1880/charger
```
Hoặc từ điện thoại/máy tính khác trong cùng mạng Wi-Fi:
```
http://<IP_MAY_TINH>:1880/charger
```

### Các chế độ hoạt động trên giao diện
Nhấn nút **Kết nối** trên thanh công cụ để chuyển nhanh giữa 3 chế độ:
- **MQTT Broker (Khuyên dùng)**: Nhận dữ liệu thời gian thực từ ESP32 qua `charger/station/telemetry` và gửi lệnh tức thì qua `charger/station/control`. Khi ESP32 gửi gói tin MQTT đầu tiên, Node-RED sẽ tự động chuyển sang trạng thái `MQTT LIVE`.
- **HTTP Polling**: Node-RED tự động gọi API `http://<IP_ESP32>/api/status` mỗi giây (không cần Mosquitto).
- **Demo giả lập**: Mô phỏng 4 kịch bản thực tế của mạch ghép Diode (*Nắng tốt 100% NLMT*, *Mây che kết hợp D1+D2*, *Ban đêm dùng lưới 5V*, *Lỗi quá nhiệt*) để kiểm thử hoặc thuyết trình đồ án mà chưa cần cắm phần cứng.

Ngoài ra, bạn vẫn có thể truy cập trực tiếp IP của ESP32 (`http://<IP_ESP32>/`) như giao diện dự phòng độc lập khi không bật máy tính.
