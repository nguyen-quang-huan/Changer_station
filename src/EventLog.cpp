#include "EventLog.h"
#include <stdarg.h>
#include <stdio.h>

EventEntry EventLog::_entries[EVENT_LOG_CAPACITY];
uint8_t EventLog::_head  = 0;
uint8_t EventLog::_count = 0;

void EventLog::add(const char* fmt, ...) {
  char buf[EVENT_LOG_MSG_LEN];
  va_list args;
  va_start(args, fmt);
  vsnprintf(buf, sizeof(buf), fmt, args);
  va_end(args);

  // Loai bo ky tu xuong dong cuoi chuoi neu co
  size_t len = strlen(buf);
  while (len > 0 && (buf[len - 1] == '\n' || buf[len - 1] == '\r')) {
    buf[--len] = '\0';
  }

  EventEntry& slot = _entries[_head];
  slot.timestampSec = millis() / 1000UL;
  strncpy(slot.message, buf, EVENT_LOG_MSG_LEN - 1);
  slot.message[EVENT_LOG_MSG_LEN - 1] = '\0';

  _head = (_head + 1) % EVENT_LOG_CAPACITY;
  if (_count < EVENT_LOG_CAPACITY) {
    _count++;
  }

  Serial.printf("[%lu s] %s\n", (unsigned long)slot.timestampSec, slot.message);
}

uint8_t EventLog::count() {
  return _count;
}

bool EventLog::get(uint8_t indexFromOldest, EventEntry& out) {
  if (indexFromOldest >= _count) return false;
  uint8_t oldestIdx = (_count < EVENT_LOG_CAPACITY) ? 0 : _head;
  uint8_t idx = (oldestIdx + indexFromOldest) % EVENT_LOG_CAPACITY;
  out = _entries[idx];
  return true;
}

void EventLog::clear() {
  _head = 0;
  _count = 0;
}
