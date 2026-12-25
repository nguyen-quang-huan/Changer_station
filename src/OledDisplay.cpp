#include "OledDisplay.h"
#include "EventLog.h"

OledDisplay::OledDisplay()
  : _oled1(128, 64, &Wire, -1),
    _oled2(128, 64, &Wire, -1),
    _oled1Online(false),
    _oled2Online(false) {}

void OledDisplay::begin() {
  if (_oled1.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR_SLOT1)) {
    _oled1Online = true;
    _oled1.clearDisplay();
    _oled1.setTextColor(SSD1306_WHITE);
    _oled1.setTextWrap(false);
    _oled1.display();
    EventLog::add("[OLED] O1 (0x%02X): OK", OLED_ADDR_SLOT1);
  } else {
    EventLog::add("[OLED] O1 (0x%02X): KHONG TIM THAY!", OLED_ADDR_SLOT1);
  }

  if (_oled2.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR_SLOT2)) {
    _oled2Online = true;
    _oled2.clearDisplay();
    _oled2.setTextColor(SSD1306_WHITE);
    _oled2.setTextWrap(false);
    _oled2.display();
    EventLog::add("[OLED] O2 (0x%02X): OK", OLED_ADDR_SLOT2);
  } else {
    EventLog::add("[OLED] O2 (0x%02X): KHONG TIM THAY!", OLED_ADDR_SLOT2);
  }
}

void OledDisplay::renderSlot(Adafruit_SSD1306& oled, const BatterySlot& slot) {
  oled.clearDisplay();
  oled.setTextSize(1);

  // Dong 0: Kenh + Trang thai + Relay [ON]/[OFF]
  oled.setCursor(0, 0);
  oled.printf("K%d:%s", slot.getId(), slot.getStatusText());
  oled.setCursor(98, 0);
  oled.print(slot.isRelayActive() ? "[ON]" : "[OFF]");
  oled.drawLine(0, 10, 127, 10, SSD1306_WHITE);

  // Dong 1: Thanh % pin (SoC)
  uint8_t soc = slot.getSocPercent();
  oled.drawRect(0, 13, 88, 9, SSD1306_WHITE);
  oled.fillRect(88, 15, 2, 5, SSD1306_WHITE);
  int fillW = (int)((84UL * soc) / 100UL);
  if (fillW > 0) {
    oled.fillRect(2, 15, fillW, 5, SSD1306_WHITE);
  }
  oled.setCursor(94, 14);
  if (slot.hasBattery() || slot.getStatus() == STATUS_FULL) {
    oled.printf("%3u%%", soc);
  } else {
    oled.print(" ---");
  }

  // Dong 2: Dien ap & Dong sac tu INA3221
  oled.setCursor(0, 26);
  oled.printf("V:%4.2fV I:%4.0fmA", slot.getVoltage(), slot.getCurrent() * 1000.0f);

  // Dong 3: Nhiet do DS18B20 & Cong suat nap
  oled.setCursor(0, 39);
  if (slot.isTempValid()) {
    oled.printf("T:%4.1fC P:%4.2fW", slot.getTemperature(), slot.getPower());
  } else {
    oled.printf("T:--.-C P:%4.2fW", slot.getPower());
  }

  // Dong 4: Dung luong da nap + Thoi gian sac (hoac canh bao loi)
  oled.setCursor(0, 52);
  if (slot.getStatus() == STATUS_FAULT) {
    oled.printf("! %.19s", slot.getFaultDetail());
  } else {
    uint32_t sec = slot.getChargeSeconds();
    uint32_t mins = sec / 60;
    uint32_t remSec = sec % 60;
    oled.printf("%.0fmAh  %02lu:%02lu", slot.getChargedMah(),
                (unsigned long)mins, (unsigned long)remSec);
  }

  oled.display();
}

void OledDisplay::update(const BatterySlot slots[NUM_SLOTS]) {
  if (_oled1Online) {
    renderSlot(_oled1, slots[0]);
  }
  if (_oled2Online && NUM_SLOTS >= 2) {
    renderSlot(_oled2, slots[1]);
  }
}
