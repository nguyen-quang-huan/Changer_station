# Trạm Sạc Pin 18650 Thông Minh (2 Khay) + Giám Sát NLMT (ESP32 & INA3221)

Hệ thống trạm sạc pin Li-ion 18650 2 kênh độc lập chạy trên **ESP32 (PlatformIO / Arduino)**, tích hợp cảm biến dòng/áp 3 kênh **INA3221**, cảm biến nhiệt độ **DS18B20**, **2 màn hình OLED SSD1306** và **Web Dashboard** theo dõi thời gian thực.

---

## 1. Tính năng chính

- **Tự động nhận diện & sạc thông minh từng khay:**
  - Tự nhận diện pin (`V ≥ 1.50 V`), chờ ổn định `1.5 s` rồi tự động đóng sạc.
  - Tự động chốt đầy pin (`V ≥ 4.15 V` & `I ≤ 80 mA` trong `3 s`) và khóa sạc chống sạc nhồi.
  - Phát hiện rút pin hoặc hở tiếp xúc (`I < 15 mA` khi pin chưa đầy).
  - Hỗ trợ **xung đánh thức pin bị khóa BMS** (kích hoạt chủ động từ Web/Serial, giới hạn tối đa 3 xung để bảo vệ relay).
- **Bảo vệ đa tầng & tự phục hồi:**
  - Bảo vệ **quá áp** (`> 4.25 V`), **quá dòng** (`> 1.50 A`), **quá nhiệt** (`> 50.0 °C`).
  - Phát hiện mất kết nối **INA3221** (tự khôi phục bus I2C) và mất cảm biến nhiệt **DS18B20** trong lúc vận hành.
  - Tích hợp **Hardware Watchdog Timer (10 s)** và khởi tạo an toàn `RELAY_OFF` ngay khi cấp nguồn.
- **Đo lường năng lượng & SoC %:**
  - Ước lượng `% pin (SoC)` có bù sụt áp nội trở khi đang sạc.
  - Tích lũy dung lượng nạp (**mAh / Wh**), thời gian sạc (`mm:ss`) cho từng khay và sản lượng điện mặt trời (**Wh / Peak W**).
- **Hiển thị trên Node-RED (thuần MQTT):** ESP32 chỉ giao tiếp MQTT qua Mosquitto (`charger/station/telemetry`, `lwt`, `control`) — không chạy HTTP WebServer và không có chế độ Demo. Giao diện Web Dashboard (`http://localhost:1880/charger`) nằm ở [nodered/](nodered/README.md).
- **Hiển thị 2× OLED SSD1306** trực tiếp tại trạm sạc + tự động kết nối lại Wi-Fi STA & MQTT khi mất mạng.

---

## 2. Sơ đồ phần cứng & Kiến trúc nguồn lai

- Sơ đồ nguyên lý trực quan: [docs/schematic.svg](docs/schematic.svg)
- Báo cáo đánh giá mạch chi tiết: [docs/HARDWARE_EVALUATION.md](docs/HARDWARE_EVALUATION.md)
- **Nguồn lai ưu tiên NLMT:** Tấm NLMT `6V–3W` → `INA3221 CH1` → Sạc pin đệm (`CN3791 6V` / `TP4056 500mA`) → Pin đệm `18650 (1S2P/1S3P)` → Boost `5.25V (≥ 2.5A)` ghép **2× Diode Schottky 3A (`SS34`/`1N5822`)** + tụ giữ áp `1000µF` cùng **Adapter dự phòng `5.0V (≥ 2A)`**. Khuyến nghị đặt dòng sạc 2 khay TP4056 ở **`500 mA`** (`R_prog = 2.4 kΩ`).

| Chân ESP32 | Chức năng | Thiết bị kết nối |
|---|---|---|
| `GPIO 21` | `I2C SDA` | INA3221 (`0x40`), OLED O1 (`0x3C`), OLED O2 (`0x3D`) |
| `GPIO 22` | `I2C SCL` | INA3221 (`0x40`), OLED O1 (`0x3C`), OLED O2 (`0x3D`) |
| `GPIO 17` | `1-Wire DQ` | 2× DS18B20 (kéo trở `4.7 kΩ` lên `3.3 V`) |
| `GPIO 25` | `RELAY_1` | Relay đóng/ngắt nguồn 5V vào TP4056 Khay 1 (Active HIGH) |
| `GPIO 26` | `RELAY_2` | Relay đóng/ngắt nguồn 5V vào TP4056 Khay 2 (Active HIGH) |

Phân kênh INA3221 (`0x40`):
- `CH1`: Tấm pin năng lượng mặt trời (`SolarMonitor`)
- `CH2`: Khay pin 1 (`BatterySlot 1`)
- `CH3`: Khay pin 2 (`BatterySlot 2`)

---

## 3. Cấu trúc mã nguồn

```text
├── include/
│   ├── Config.h             # Pinout, MQTT topics, ngưỡng an toàn, hằng số hệ thống
│   ├── Secrets.example.h    # Mẫu cấu hình Wi-Fi & MQTT_HOST (copy thành Secrets.h)
│   ├── EventLog.h           # Ring buffer nhật ký sự kiện
│   ├── Ina3221Sensor.h      # Driver INA3221 3 kênh + tự phục hồi bus I2C
│   ├── BatterySlot.h        # Máy trạng thái sạc, bảo vệ, đo mAh/Wh, SoC%
│   ├── SolarMonitor.h       # Giám sát công suất & sản lượng NLMT
│   ├── OledDisplay.h        # Điều khiển 2 màn hình OLED SSD1306
│   └── MqttBridge.h         # Wi-Fi STA + MQTT PubSubClient (telemetry/lwt/control)
├── src/                     # Triển khai tương ứng + main.cpp
├── nodered/                 # flows.json (Dashboard /charger thuần MQTT), mosquitto_local.conf, README
├── test/                    # Kiểm thử logic máy trạng thái (unit tests)
├── docs/
│   ├── schematic.svg        # Sơ đồ nguyên lý phần cứng
│   └── HARDWARE_EVALUATION.md
└── platformio.ini
```

---

## 4. Hướng dẫn cài đặt & biên dịch

1. Sao chép `include/Secrets.example.h` thành `include/Secrets.h` (đã nằm trong `.gitignore`), điền `WIFI_SSID`, `WIFI_PASSWORD` và **`MQTT_HOST`** (IP LAN Wi-Fi của máy chạy Node-RED/Mosquitto).
2. Biên dịch bằng PlatformIO:
   ```bash
   pio run
   ```
   *(Lưu ý: `platformio.ini` đã cấu hình `build_dir = ${sysenv.TEMP}/pio_changer_station/build` để biên dịch mượt ngay cả khi đường dẫn thư mục dự án trên Windows có dấu tiếng Việt.)*
3. Nạp firmware & mở Serial Monitor (`115200 baud`):
   ```bash
   pio run -t upload
   pio device monitor
   ```

### Lệnh điều khiển qua Serial Monitor (`115200 baud`)
- `1` / `2`: Bật hoặc tắt sạc thủ công Khay 1 / Khay 2
- `w` / `W`: Kích hoạt xung đánh thức pin bị khóa BMS trên Khay 1 / Khay 2
- `r`: Xóa lỗi tất cả các khay
- `h`: Hiển thị hướng dẫn lệnh

### Giao thức MQTT (`include/Config.h`)
- `charger/station/telemetry` (ESP32 → Node-RED, mỗi 1 s) — JSON thông số Khay 1, Khay 2, NLMT, Wi-Fi, giới hạn an toàn.
- `charger/station/lwt` (retained) — `online` / `offline` (Last Will).
- `charger/station/control` (Node-RED → ESP32) — `{"slot":1,"cmd":"toggle|on|off|wake|reset|stop_all|reset_all|reset_solar"}`.

Xem hướng dẫn mở Mosquitto + Node-RED + giao diện `http://localhost:1880/charger` tại [nodered/README.md](nodered/README.md).
