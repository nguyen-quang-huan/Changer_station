# Đánh Giá Sơ Đồ Phần Cứng & Thiết Kế Mạch — Trạm Sạc Pin 18650 (2 Khay) + Nguồn Lai NLMT & Adapter 5V

> Sơ đồ nguyên lý trực quan: xem file [schematic.svg](./schematic.svg).

---

## 1. Tổng quan kiến trúc phần cứng (Cấu hình nguồn lai thực tế)

Hệ thống sử dụng **ESP32 DevKit V1 (WROOM-32)** làm bộ điều khiển trung tâm, vận hành bằng **kiến trúc nguồn lai ưu tiên NLMT + dự phòng Adapter 5V (Diode OR-ing)**:

| Khối chức năng | Linh kiện | Chân ESP32 / Địa chỉ | Ghi chú kỹ thuật |
|---|---|---|---|
| **Nguồn NLMT** | Tấm PV `6V – 3W` (`Voc ≈ 7.2–7.8V`, `Imp ≈ 0.5A`) | Đo qua `INA3221 CH1` | An toàn tuyệt đối với giới hạn `26V / 1.638A` của INA3221 |
| **Lưu trữ & tăng áp** | Sạc đệm (`CN3791 6V` hoặc `TP4056 500mA`) + Pin đệm `1S2P/1S3P` + **Boost `5.25V` (≥ 2.5A)** | Đầu ra qua `D1` | Chỉnh Boost **cao hơn Adapter `0.25V`** để ưu tiên xả NLMT trước |
| **Nguồn lưới dự phòng** | Adapter `5.0V` (≥ 2A–3A) | Đầu ra qua `D2` | Tự động gánh tải khi pin đệm cạn (Boost ngắt về `0V`) |
| **Mạch ghép nguồn OR-ing** | **2× Diode Schottky 3A** (`SS34` / `1N5822`) + **Tụ `1000µF/16V`** | Rail chính `4.70–4.95V` | **Không dùng 1N4007**; tụ `1000µF` giữ áp chống reset ESP32 khi chuyển nguồn |
| **Đo dòng & áp 3 kênh** | 1× INA3221 (High-side, shunt `0.1Ω`) | I2C `0x40` (`GPIO21`=SDA, `GPIO22`=SCL) | `CH1`=NLMT, `CH2`=Khay 1, `CH3`=Khay 2 (`A0` nối GND) |
| **Hiển thị cục bộ** | 2× OLED SSD1306 128×64 | I2C `0x3C` (O1) & `0x3D` (O2) | O2 hàn chuyển điện trở địa chỉ sang `0x7A/0x3D` |
| **Đo nhiệt độ cell pin** | 2× DS18B20 | 1-Wire `GPIO17` | **Bắt buộc** có 1 điện trở kéo lên `4.7 kΩ` lên `3.3 V` |
| **Đóng/ngắt kênh sạc** | 2× Relay 5V (Active HIGH) | `GPIO25` (R1), `GPIO26` (R2) | Ngắt đường nguồn rail chính vào `TP4056 IN+` |
| **Mạch sạc 2 khay** | 2× Module TP4056 loại **4 chân** (khuyến nghị **`500 mA`**) | Đầu ra nối qua `INA3221 CH2/CH3` vào Pin 1 & 2 | Đổi `R_prog = 2.4 kΩ` để giảm tổng dòng tải cho nguồn lai |

---

## 2. Phân tích bài toán công suất cho cấu hình nguồn lai (`6V–3W` + Pin đệm + Adapter `5V`)

| Chế độ vận hành | Dòng tiêu thụ (tại rail 5V) | Công suất | Dòng rút từ pin đệm `3.7V` (Boost η≈85%) | Đánh giá khả thi |
|---|---:|---:|---:|---|
| **Chờ / Giám sát** (ESP32 Wi-Fi + 2 OLED + cảm biến) | `~0.22 A` | `~1.1 W` | `~0.35 A` | Tấm `6V–3W` (thực tế `1.8–2.4W`) đủ nuôi & sạc dư vào pin đệm |
| **Sạc 2 khay `500 mA`** (Khuyên dùng, `R_prog = 2.4 kΩ`) | `~1.35 A` | `~6.5 W` | `~2.06 A` | **Ổn định, mát mạch** với pin đệm `1S2P/1S3P` + Boost ≥ 2.5A + Adapter 5V/2A |
| **Sạc 2 khay `1000 mA`** (Mặc định TP4056 `1.2 kΩ`) | `~2.40 A` | `~12.0 W` | **`~3.80 A`** | **Quá tải** nếu dùng 1 cell đệm hoặc Boost nhỏ (`MT3608`), dễ sụt áp/ngắt BMS |

> **Kết luận công suất:** Kiến trúc nguồn lai **khả thi và hợp lý cho Đồ Án 2** khi kết hợp **pin đệm `1S2P/1S3P` + Boost `5.25V ≥ 2.5A` + hạ dòng sạc 2 khay TP4056 về `500 mA`** (và dùng Adapter `5.0V ≥ 2A` dự phòng khi hết nắng/cạn pin đệm).

---

## 3. Đánh giá chi tiết ưu điểm & 6 rủi ro kỹ thuật cần kiểm soát

### 3.1. Các điểm thiết kế tốt (Đạt yêu cầu)
1. **Phân bổ GPIO hợp lý, an toàn boot:** Cả 5 chân (`GPIO 21, 22, 17, 25, 26`) đều **không phải strapping pin** (`0, 2, 5, 12, 15`) và không dùng chân chỉ-input (`34–39`) cho Relay. *(Chỉ tránh board ESP32-WROVER có PSRAM vì chiếm `GPIO17`.)*
2. **Tấm `6V–3W` rất khớp thông số INA3221 `CH1`:** `Voc ≈ 7.5V ≪ 26V` và `I ≈ 0.5A ≪ 1.638A` → giữ nguyên shunt `0.1 Ω` mặc định cho độ phân giải dòng `0.4 mA/LSB` mà không cần sửa mạch INA3221.

### 3.2. Các điểm rủi ro NGHIÊM TRỌNG cần kiểm tra trên mạch thật

#### [RỦI RO 1 — MẠCH GHÉP NGUỒN] Bẫy điện áp OR-ing & chọn sai Diode
- **Nếu nối trực tiếp Pin 18650 (`3.7–4.2V`) qua diode với Adapter `5.0V`:** Adapter luôn cao áp hơn nên gánh 100% tải (NLMT không bao giờ được ưu tiên), và khi rút Adapter nguồn sụt xuống `~3.35V` khiến Relay, TP4056 và ESP32 ngừng hoạt động.
- **Cách đấu chuẩn:**
  1. Bắt buộc có **mạch Boost sau pin đệm**, chỉnh điện áp ra **`5.25 V`** (cao hơn Adapter `5.0 V` khoảng `0.25 V`) để ưu tiên nhánh NLMT.
  2. Dùng **2× Diode Schottky 3A** (`SS34` / `1N5822`, `Vf ≈ 0.3–0.35 V`) — **tuyệt đối không dùng `1N4007`** (chỉ chịu `1A`, sụt áp `0.8–1.0V`).
  3. Lắp **tụ hóa `C1 = 1000 µF / 16V`** ngay sau điểm giao Cathode `D1 + D2` và **`C2 = 100 µF`** sát chân `VIN` ESP32 để giữ áp liên tục khi chuyển nguồn.

#### [RỦI RO 2 — QUAN TRỌNG NHẤT VỚI FIRMWARE] Vị trí đặt Relay R1, R2
- Trong firmware, khi Relay **TẮT (`OFF`)**, ESP32 vẫn cần đọc `V_bat >= 1.50 V` qua `INA3221 CH2/CH3` để nhận diện có pin và tự đóng sạc.
- **Bắt buộc đặt Relay cắt đường nguồn vào `TP4056 IN+`**, KHÔNG cắt giữa `INA3221` và cực dương pin 18650:
  - `Rail chính (sau D1+D2)` → `Relay COM/NO` → `TP4056 IN+`
  - `TP4056 BAT+` → `INA3221 IN2+/IN3+` → `[0.1Ω]` → `INA3221 IN2-/IN3-` → `Pin 18650 (+)`

#### [RỦI RO 3] Bảo vệ mạch sạc pin đệm trước điện áp hở mạch `Voc` của tấm `6V–3W`
- Dưới nắng gắt không tải, tấm `6V` có thể đạt `Voc = 7.2 – 7.8 V`, rất sát giới hạn chịu áp tuyệt đối `8.0 V` của IC `TP4056`.
- **Khuyến nghị:** Dùng mạch sạc NLMT chuyên dụng **`CN3791` (bản 6V)**; nếu tận dụng `TP4056` sạc đệm thì mắc nối tiếp 1 diode hạ áp ở ngõ vào `IN+` và đổi `R_prog = 2.4 kΩ` (`500 mA`) để tránh kéo sập áp tấm pin.

#### [RỦI RO 4] Xung đột Mass chung (Common GND) với TP4056 loại 6 chân (có DW01)
- INA3221 yêu cầu **chung mass (Common GND)** giữa cả 3 kênh và ESP32. TP4056 loại 6 chân tách riêng `B-` và `OUT-` qua MOSFET bảo vệ DW01 → dễ bị nối tắt hoặc sai phép đo nếu nối nhầm.
- **Khuyến nghị:** Dùng **TP4056 loại 4 chân** (chung `IN- = B-`) cho 2 khay sạc vì ESP32 + INA3221 + DS18B20 đã đảm nhận giám sát & ngắt bảo vệ.

#### [RỦI RO 5] Mức logic kích Relay 3.3V & nâng cấp MOSFET
- ESP32 xuất `3.3 V` ở `GPIO25/26`. Cần kiểm tra module Relay 5V Active HIGH đóng dứt khoát ở `3.3 V` (nếu chập chờn thì thêm tầng đệm NPN `2N2222`).
- **Nâng cấp phiên bản PCB v2:** Thay Relay cơ bằng **MOSFET kênh P (`AO3401` / `IRF9540N`) + NPN `2N2222`** để loại bỏ dòng nuôi cuộn hút `140 mA` (tiết kiệm `~0.7 W` cho nguồn NLMT!), không mòn tiếp điểm và không gây nhiễu EMI.

#### [RỦI RO 6] Trở kéo lên (Pull-up) trên Bus I2C và 1-Wire
- **Bus 1-Wire (`GPIO17`):** Bắt buộc có **1 điện trở kéo lên `4.7 kΩ` từ `DQ` lên `3.3 V`**, cấp `VDD = 3.3 V` trực tiếp (không dùng Parasitic Power).
- **Bus I2C (`GPIO21 / GPIO22`):** Nếu cả INA3221 và 2 OLED đều hàn sẵn trở kéo `4.7 kΩ`, tổng trở tương đương là $4.7 / 3 \approx 1.57\text{ k}\Omega$ (chấp nhận được ở 100 kHz, nhưng nên đo kiểm tra để không nhỏ hơn `1.5 kΩ`).

---

## 4. Bảng chấm điểm & lộ trình hoàn thiện phần cứng

| Hạng mục | Hiện trạng sau điều chỉnh | Đánh giá | Hành động cần kiểm tra khi lắp mạch |
|---|---|---|---|
| **Nguồn lai (6V-3W + Pin đệm + Boost + 2 Diode + Adapter)** | OR-ing ưu tiên NLMT (`5.25V` vs `5.0V`) | **Khá tốt (8.5/10)** | Chỉnh đúng Boost `5.25V`, dùng Schottky `3A`, tụ `1000µF`, hạ TP4056 về `500mA` |
| **Phân bổ GPIO ESP32** | `21, 22, 17, 25, 26` | **Tốt (9/10)** | Không đụng strapping pins; dùng ESP32-WROOM-32 chuẩn |
| **Cảm biến INA3221** | 1× INA3221 `0x40` (`0.1Ω`) | **Rất tốt (9/10)** | Khớp hoàn toàn với tấm `6V–3W` và 2 khay sạc `0.5A–1A` |
| **Đóng/ngắt sạc** | Relay 5V đặt trước TP4056 `IN+` | **Tốt (7.5/10)** | Kiểm tra kích ổn định ở `3.3V`; bản v2 nên đổi P-MOSFET để tiết kiệm `140mA` |
| **Cảm biến nhiệt DS18B20** | 2× DS18B20 trên `GPIO17` | **Tốt (8.5/10)** | Bắt buộc trở kéo `4.7kΩ`; dán sát thân cell pin & khóa địa chỉ ROM trong `Config.h` |
