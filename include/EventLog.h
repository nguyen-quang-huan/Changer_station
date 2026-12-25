#pragma once
#include <Arduino.h>

constexpr uint8_t EVENT_LOG_CAPACITY = 16;
constexpr size_t  EVENT_LOG_MSG_LEN  = 80;

struct EventEntry {
  uint32_t timestampSec;
  char message[EVENT_LOG_MSG_LEN];
};

class EventLog {
private:
  static EventEntry _entries[EVENT_LOG_CAPACITY];
  static uint8_t _head;
  static uint8_t _count;

public:
  static void add(const char* fmt, ...);
  static uint8_t count();
  static bool get(uint8_t indexFromOldest, EventEntry& out);
  static void clear();
};
