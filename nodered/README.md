# Node-RED — Giao diện Web thuần MQTT

`flows.json` giữ nguyên toàn bộ giao diện Web Dashboard (`http://localhost:1880/charger` gồm 4 trang: **Tổng quan**, **Khay sạc**, **Biểu đồ**, **Nhật ký và bảo vệ**), nhưng đã **bỏ hoàn toàn chế độ Demo và HTTP polling tới ESP32**. ESP32 ↔ Node-RED giao tiếp **100% qua MQTT**.

## 1. Luồng dữ liệu MQTT

| Hướng | Topic | Nội dung |
|---|---|---|
| ESP32 → Node-RED | `charger/station/telemetry` (mỗi 1 s) | JSON: `s1`, `s2`, `solar`, `wifi`, `limits`, `sys` |
| ESP32 → Node-RED | `charger/station/lwt` (retained) | `online` / `offline` (Last Will & Testament) |
| Node-RED → ESP32 | `charger/station/control` | `{"slot":1,"cmd":"toggle"}` |

Lệnh hỗ trợ: `toggle`, `on`, `off`, `wake`, `reset`, `stop_all`, `reset_all`, `reset_solar`.

## 2. Thứ tự mở và chạy sau khi nạp firmware ESP32

### Bước 1 — Kiểm tra IP & cấu hình ESP32 (`include/Secrets.h`)
Chạy `ipconfig` trên Windows → xem **Wireless LAN adapter Wi-Fi → IPv4 Address** (hiện tại là `192.168.1.18`, **không** dùng IP của VMware như `192.168.84.1`). Đảm bảo `MQTT_HOST` trong `include/Secrets.h` khớp IP đó trước khi nạp.

### Bước 2 — Mở MQTT Broker (Mosquitto)
File cấu hình sẵn: [mosquitto_local.conf](mosquitto_local.conf)
```powershell
& "C:\Program Files\mosquitto\mosquitto.exe" -c "nodered\mosquitto_local.conf" -v
```
*(Nếu Windows báo cổng `1883` đang bị chiếm bởi service Mosquitto chạy ngầm, mở `services.msc` để dừng service đó hoặc thêm `listener 1883 0.0.0.0` + `allow_anonymous true` vào `C:\Program Files\mosquitto\mosquitto.conf` rồi restart service.)*

Cho phép cổng **1883 TCP** qua Windows Firewall nếu ESP32 không kết nối được (PowerShell Run as Administrator):
```powershell
New-NetFirewallRule -DisplayName "Mosquitto MQTT 1883" -Direction Inbound -Protocol TCP -LocalPort 1883 -Action Allow
```

### Bước 3 — Mở Node-RED & import `flows.json`
Mở một cửa sổ terminal khác:
```powershell
node-red
```
1. Mở **`http://localhost:1880`**
2. Nếu trước đó đã có tab `Trạm Sạc NLMT` cũ: xóa tab cũ (hoặc import rồi xóa bản trùng).
3. Menu (☰) → **Import** → chọn file `nodered\flows.json` → **Deploy**.
4. Kiểm tra 2 node `MQTT Telemetry` và `MQTT LWT Status` có chấm xanh **`connected`**.

### Bước 4 — Cắm/bật ESP32 & xem Serial Monitor (`115200 baud`)
Kiểm tra thấy đủ 2 dòng:
- `[WIFI] Da ket noi <WIFI_SSID> (IP: ..., RSSI: ... dBm)`
- `[MQTT] Da ket noi 192.168.1.18:1883`

### Bước 5 — Mở giao diện Web Dashboard
Mở trình duyệt vào:
- **`http://localhost:1880/charger`**

Góc trên bên phải hiện **`MQTT LIVE • <giờ>`** màu xanh là hệ thống đã hoạt động đầy đủ.
