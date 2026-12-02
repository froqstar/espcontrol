#pragma once

#include <array>
#include <bitset>
#include <cstring>

#include "family_calendar_range.h"
#include "family_calendar_response.h"

namespace espcontrol::family_calendar {

struct SliceStatus {
  int64_t updated{0};
  bool seen{false}, partial{false}, failed{false};
};

// One selected window with two fixed snapshots in external memory. Rebuilds
// only touch the spare bank. A malformed or interrupted result cannot replace
// the published data.
template<typename Snapshot>
class EventRangeCache {
 public:
  const Snapshot &snapshot() const { return banks_[active_]; }
  Window window() const { return window_; }

  template<typename Visit>
  size_t day_rows(LocalDay day, ProfileFilter filter, size_t offset, size_t limit, Visit visit) const {
    const auto slice = window_.slice_for(day.date);
    return slice == MAX_SLICES ? 0 : snapshot().day_rows(day, filter, offset, limit, visit, 1u << slice);
  }

  SliceStatus status(Date date, uint8_t source) const {
    const auto slice = window_.slice_for(date);
    return slice == MAX_SLICES || source >= MAX_SOURCES ? SliceStatus{} : coverage_[slice][source];
  }

  void mark_failure(Window window, uint8_t slice, uint8_t source) {
    if (window == window_ && slice < window.slice_count() && source < MAX_SOURCES) {
      coverage_[slice][source].failed = true;
    }
  }

  Coverage accept(Window window, uint8_t slice, uint8_t source, uint8_t profiles,
                  std::string_view payload, int64_t updated) {
    if (!window.valid() || slice >= window.slice_count() || source >= MAX_SOURCES) return Coverage::MALFORMED;
    incoming_.clear();
    auto result = decode_response(payload, source, profiles, incoming_);
    if (result == Coverage::MALFORMED) {
      mark_failure(window, slice, source);
      return result;
    }

    const bool same_window = window == window_;
    const auto membership = static_cast<uint8_t>(1u << slice);
    auto &candidate = banks_[!active_];
    candidate.clear();
    if (same_window) copy_retained(candidate, source, membership, result == Coverage::COMPLETE);
    if (!merge_incoming(candidate, membership)) result = Coverage::PARTIAL;
    candidate.sort();

    if (!same_window) coverage_ = {};
    coverage_[slice][source] = {updated, true, result == Coverage::PARTIAL, false};
    window_ = window;
    active_ = !active_;
    return result;
  }

 private:
  void copy_retained(Snapshot &candidate, uint8_t source, uint8_t membership, bool complete) const {
    const auto &previous = snapshot();
    for (size_t index = 0; index < previous.count(); ++index) {
      auto event = previous.event(index);
      if (event.source == source && complete) event.slices &= ~membership;
      if (event.slices != 0) candidate.append(event, previous.title(event));
    }
  }

  bool merge_incoming(Snapshot &candidate, uint8_t membership) const {
    // Mark each matched row once per response. If two source events have the
    // same time and visible title they still occupy two rows. A multi-day row
    // returned by adjacent slices is shown once with multiple membership bits.
    std::bitset<Snapshot::CAPACITY> matched;
    bool complete = true;
    for (size_t index = 0; index < incoming_.count(); ++index) {
      auto event = incoming_.event(index);
      const char *title = incoming_.title(event);
      size_t match = 0;
      for (; match < candidate.count(); ++match) {
        auto &cached = candidate.event(match);
        if (matched[match] || cached.source != event.source || cached.all_day != event.all_day ||
            cached.interval.start != event.interval.start || cached.interval.end != event.interval.end ||
            std::strcmp(candidate.title(cached), title) != 0) continue;
        cached.slices |= membership;
        cached.tentative = event.tentative;
        break;
      }
      if (match == candidate.count()) {
        event.slices = membership;
        if (candidate.append(event, title) != AppendResult::ADDED) {
          complete = false;
          continue;
        }
      }
      matched[match] = true;
    }
    return complete;
  }

  Snapshot banks_[2];
  EventSnapshot<MAX_RESPONSE_EVENTS, MAX_RESPONSE_BYTES> incoming_;
  std::array<std::array<SliceStatus, MAX_SOURCES>, MAX_SLICES> coverage_{};
  Window window_{};
  bool active_{false};
};

using CompactEventCache = EventRangeCache<CompactSnapshot>;
using StandardEventCache = EventRangeCache<StandardSnapshot>;
static_assert(sizeof(CompactEventCache) < 36 * 1024);
static_assert(sizeof(StandardEventCache) < 48 * 1024);

}  // namespace espcontrol::family_calendar
