#pragma once

#include <bitset>
#include <cstdlib>
#include <cstring>

#include "family_calendar_range.h"

namespace espcontrol::family_calendar {

// The same local midnight is used by adjacent tiles and by successive source
// replies. Keep exact libc results, including DST changes and skipped dates.
class MonthMidnights {
 public:
  void select(Date first) {
    const char *zone = std::getenv("TZ");
    if (known_zone_ && first.day == first_.day && zone && std::strcmp(zone, zone_) == 0) return;
    ready_.reset();
    first_ = first;
    known_zone_ = zone && std::strlen(zone) < sizeof(zone_);
    if (known_zone_) std::strcpy(zone_, zone);
  }

  int64_t at(size_t day) {
    if (!ready_[day]) {
      instants_[day] = local_midnight({first_.day + static_cast<int32_t>(day)});
      ready_[day] = true;
    }
    return instants_[day];
  }

 private:
  Date first_{};
  std::bitset<MAX_VIEW_DAYS + 1> ready_;
  std::array<int64_t, MAX_VIEW_DAYS + 1> instants_{};
  char zone_[64]{};
  bool known_zone_{false};
};

struct MonthCell {
  uint8_t total{0};
  uint8_t events[2]{};
  bool complete{false};
};

template<typename Snapshot>
void collect_month_events(MonthCell *cells, MonthMidnights &midnights, DateRange range,
                          const Snapshot &events, const Window *published) {
  static_assert(Snapshot::CAPACITY <= UINT8_MAX);
  midnights.select(range.first);
  uint8_t populated = 0, timed = 0;
  for (size_t index = 0; index < events.count(); ++index) {
    const auto &event = events.event(index);
    const uint8_t slices = published ? event.slices : UINT8_MAX;
    populated |= slices;
    if (!event.all_day) timed |= slices;
  }
  for (int index = 0; index < range.days; ++index) {
    const Date date{range.first.day + index};
    const uint8_t membership = published ? 1u << published->slice_for(date) : UINT8_MAX;
    auto &cell = cells[index];
    cell.total = 0;
    if (!(membership & populated)) continue;
    LocalDay day{date, {}};
    if (membership & timed) day.instants = {midnights.at(index), midnights.at(index + 1)};
    size_t shown = 0;
    cell.total = events.day_rows(day, {}, 0, std::size(cell.events),
        [&](size_t event, const Event &, const char *) { cell.events[shown++] = event; }, published ? membership : 0);
  }
}

}  // namespace espcontrol::family_calendar
