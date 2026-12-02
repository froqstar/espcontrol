#include "family_calendar_bench.h"

#ifdef ESPCONTROL_FAMILY_CALENDAR_BENCH
#include <cstdio>

#include "esp_attr.h"
#include "esp_system.h"
#include "esphome/core/defines.h"
#if defined(USE_ESP32_CRASH_HANDLER) && defined(ESPCONTROL_UI_PROFILE_GUITION_ESP32_P4_JC8012P4A1_V3)
#include "esphome/components/esp32/crash_handler.h"
#endif

namespace espcontrol::family_calendar::bench {
namespace {
constexpr uint32_t TRACE_SIGNATURE = 0x43425431;
constexpr uint32_t CRASH_SIGNATURE = 0x43424331;
struct Trace {
  uint32_t signature;
  Calendar calendar;
  Drawing drawing;
  Transfer transfer;
};

struct CrashBoot {
  uint32_t signature;
  uint32_t trace_signature;
  Calendar calendar;
  Drawing drawing;
  Transfer transfer;
  esp_reset_reason_t reason;
};

RTC_NOINIT_ATTR volatile Trace retained;
RTC_NOINIT_ATTR volatile CrashBoot crash_boot;
Trace previous{};
esp_reset_reason_t reset_reason = ESP_RST_UNKNOWN;
bool recovered_crash{false};

const char *label(Calendar stage) {
  switch (stage) {
    case Calendar::IDLE: return "idle";
    case Calendar::OPENING: return "opening";
    case Calendar::OPEN: return "open";
    case Calendar::REQUEST: return "request";
    case Calendar::REPLY: return "reply";
    case Calendar::DECODED: return "decoded";
    case Calendar::UPDATED: return "updated";
    case Calendar::CLOSED: return "closed";
  }
  return "unknown";
}

const char *label(Drawing stage) {
  switch (stage) {
    case Drawing::IDLE: return "idle";
    case Drawing::DRAWING: return "drawing";
    case Drawing::QUEUED: return "queued";
    case Drawing::REFRESH_COMPLETE: return "refresh-complete";
  }
  return "unknown";
}

const char *label(Transfer stage) {
  switch (stage) {
    case Transfer::IDLE: return "idle";
    case Transfer::SUBMIT: return "submit";
    case Transfer::WAIT: return "wait";
    case Transfer::COMPLETE: return "complete";
  }
  return "unknown";
}
}  // namespace

void capture_boot() {
  recovered_crash = false;
  previous = {};
  reset_reason = esp_reset_reason();
  if (retained.signature == TRACE_SIGNATURE)
    previous = {TRACE_SIGNATURE, retained.calendar, retained.drawing, retained.transfer};
#if defined(USE_ESP32_CRASH_HANDLER) && defined(ESPCONTROL_UI_PROFILE_GUITION_ESP32_P4_JC8012P4A1_V3)
  const bool crash_data = esphome::esp32::crash_handler_has_data();
#else
  const bool crash_data = false;
#endif
  if (crash_data) {
    // The 10-inch V3 clears the saved crash and reboots again before its
    // network logging starts. Retain the original checkpoint for that boot.
    crash_boot.trace_signature = previous.signature;
    crash_boot.calendar = previous.calendar;
    crash_boot.drawing = previous.drawing;
    crash_boot.transfer = previous.transfer;
    crash_boot.reason = reset_reason;
    crash_boot.signature = CRASH_SIGNATURE;
  } else {
    if (reset_reason == ESP_RST_SW && crash_boot.signature == CRASH_SIGNATURE) {
      previous = {crash_boot.trace_signature, crash_boot.calendar, crash_boot.drawing, crash_boot.transfer};
      reset_reason = crash_boot.reason;
      recovered_crash = true;
    }
    crash_boot.signature = 0;
  }
  retained.calendar = Calendar::IDLE;
  retained.drawing = Drawing::IDLE;
  retained.transfer = Transfer::IDLE;
  retained.signature = TRACE_SIGNATURE;
}

std::string previous_boot_report() {
  char report[132];
  std::snprintf(report, sizeof(report), "reset=%u recovery=%s trace=%s calendar=%s draw=%s transfer=%s",
                static_cast<unsigned>(reset_reason), recovered_crash ? "second-boot" : "direct",
                previous.signature ? "retained" : "none",
                label(previous.calendar), label(previous.drawing), label(previous.transfer));
  return report;
}

void record(Calendar stage) { retained.calendar = stage; }
void record(Drawing stage) { retained.drawing = stage; }
void record(Transfer stage) { retained.transfer = stage; }

}  // namespace espcontrol::family_calendar::bench
#endif
