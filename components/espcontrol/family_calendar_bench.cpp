#include "family_calendar_bench.h"

#ifdef ESPCONTROL_FAMILY_CALENDAR_BENCH
#include <cstdio>

#include "esp_attr.h"
#include "esp_system.h"

namespace espcontrol::family_calendar::bench {
namespace {
constexpr uint32_t TRACE_SIGNATURE = 0x43425431;
struct Trace {
  uint32_t signature;
  Calendar calendar;
  Drawing drawing;
  Transfer transfer;
};

RTC_NOINIT_ATTR volatile Trace retained;
Trace previous{};
esp_reset_reason_t reset_reason = ESP_RST_UNKNOWN;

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
  reset_reason = esp_reset_reason();
  if (retained.signature == TRACE_SIGNATURE)
    previous = {TRACE_SIGNATURE, retained.calendar, retained.drawing, retained.transfer};
  retained.calendar = Calendar::IDLE;
  retained.drawing = Drawing::IDLE;
  retained.transfer = Transfer::IDLE;
  retained.signature = TRACE_SIGNATURE;
}

std::string previous_boot_report() {
  char report[112];
  std::snprintf(report, sizeof(report), "reset=%u trace=%s calendar=%s draw=%s transfer=%s",
                static_cast<unsigned>(reset_reason), previous.signature ? "retained" : "none",
                label(previous.calendar), label(previous.drawing), label(previous.transfer));
  return report;
}

void record(Calendar stage) { retained.calendar = stage; }
void record(Drawing stage) { retained.drawing = stage; }
void record(Transfer stage) { retained.transfer = stage; }

}  // namespace espcontrol::family_calendar::bench
#endif
