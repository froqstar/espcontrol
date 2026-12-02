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

// The published bank can be read without working buffers. An interrupted
// result cannot replace the published data.
template<typename Snapshot>
class EventRangeCache {
 public:
  struct Bank {
    Snapshot events;
    std::array<std::array<SliceStatus, MAX_SOURCES>, MAX_SLICES> coverage{};
    Window window{};
  };
  using Incoming = EventSnapshot<MAX_RESPONSE_EVENTS, MAX_RESPONSE_BYTES>;
  struct Storage {
    Bank *published;
    Bank *spare{nullptr};
    Incoming *incoming{nullptr};
  };

  explicit EventRangeCache(Bank &published) : storage_{&published} {}
  EventRangeCache(const EventRangeCache &) = delete;
  EventRangeCache &operator=(const EventRangeCache &) = delete;

  void set_working_buffers(Bank *spare, Incoming *incoming) {
    storage_.spare = spare;
    storage_.incoming = incoming;
  }

  Storage storage() const { return storage_; }
  const Snapshot &snapshot() const { return storage_.published->events; }
  Window window() const { return storage_.published->window; }

  template<typename Visit>
  size_t day_rows(LocalDay day, ProfileFilter filter, size_t offset, size_t limit, Visit visit) const {
    const auto slice = window().slice_for(day.date);
    return slice == MAX_SLICES ? 0 : snapshot().day_rows(day, filter, offset, limit, visit, 1u << slice);
  }

  SliceStatus status(Date date, uint8_t source) const {
    const auto slice = window().slice_for(date);
    return slice == MAX_SLICES || source >= MAX_SOURCES ? SliceStatus{} : storage_.published->coverage[slice][source];
  }

  int64_t last_update(DateRange visible) const {
    int64_t updated = 0;
    for (uint8_t slice = 0; slice < window().slice_count(); ++slice) {
      const auto range = window().slice(slice);
      if (range.first.day >= visible.end().day || visible.first.day >= range.end().day) continue;
      for (const auto &source : storage_.published->coverage[slice])
        if (source.seen) updated = std::max(updated, source.updated);
    }
    return updated;
  }

  void mark_failure(Window window, uint8_t slice, uint8_t source) {
    if (window == this->window() && slice < window.slice_count() && source < MAX_SOURCES) {
      storage_.published->coverage[slice][source].failed = true;
    }
  }

  Coverage accept(Window window, uint8_t slice, uint8_t source, uint8_t profiles,
                  std::string_view payload, int64_t updated) {
    if (!window.valid() || slice >= window.slice_count() || source >= MAX_SOURCES) return Coverage::MALFORMED;
    if (!storage_.spare || !storage_.incoming) {
      mark_failure(window, slice, source);
      return Coverage::MALFORMED;
    }
    auto &incoming = *storage_.incoming;
    incoming.clear();
    auto result = decode_response(payload, source, profiles, incoming);
    if (result == Coverage::MALFORMED) {
      mark_failure(window, slice, source);
      return result;
    }

    const bool same_window = window == this->window();
    const auto membership = static_cast<uint8_t>(1u << slice);
    auto &candidate = *storage_.spare;
    candidate.events.clear();
    if (same_window) copy_retained(candidate.events, source, membership, result == Coverage::COMPLETE);
    if (!merge_incoming(candidate.events, membership, incoming)) result = Coverage::PARTIAL;
    candidate.events.sort();

    if (same_window) candidate.coverage = storage_.published->coverage;
    else candidate.coverage = {};
    candidate.coverage[slice][source] = {updated, true, result == Coverage::PARTIAL, false};
    candidate.window = window;
    std::swap(storage_.published, storage_.spare);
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

  static bool merge_incoming(Snapshot &candidate, uint8_t membership, const Incoming &incoming) {
    // Mark each matched row once per response. If two source events have the
    // same time and visible title they still occupy two rows. A multi-day row
    // returned by adjacent slices is shown once with multiple membership bits.
    std::bitset<Snapshot::CAPACITY> matched;
    bool complete = true;
    for (size_t index = 0; index < incoming.count(); ++index) {
      auto event = incoming.event(index);
      const char *title = incoming.title(event);
      size_t match = 0;
      for (; match < candidate.count(); ++match) {
        auto &cached = candidate.event(match);
        if (matched[match] || cached.source != event.source || cached.all_day != event.all_day ||
            cached.interval.start != event.interval.start || cached.interval.end != event.interval.end ||
            std::strcmp(candidate.title(cached), title) != 0) continue;
        cached.slices |= membership;
        cached.tentative = event.tentative;
        cached.profiles = event.profiles;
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

  Storage storage_;
};

using CompactEventCache = EventRangeCache<CompactSnapshot>;
using StandardEventCache = EventRangeCache<StandardSnapshot>;
static_assert(sizeof(CompactEventCache::Bank) < 16 * 1024);
static_assert(2 * sizeof(CompactEventCache::Bank) + sizeof(CompactEventCache::Incoming) < 37 * 1024);
static_assert(2 * sizeof(StandardEventCache::Bank) + sizeof(StandardEventCache::Incoming) < 48 * 1024);

}  // namespace espcontrol::family_calendar
