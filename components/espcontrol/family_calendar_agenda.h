#pragma once

#include "family_calendar_events.h"

namespace espcontrol::family_calendar {

enum class AgendaRowKind : uint8_t { EMPTY, ALL_DAY, TIMED, EVENT };

struct AgendaRow {
  AgendaRowKind kind{AgendaRowKind::EMPTY};
  uint8_t event{0};
};

class DayAgenda {
 public:
  void clear() { count_ = all_day_ = 0; }
  void append(size_t event, bool all_day) {
    if (count_ == events_.size() || event >= events_.size()) return;
    events_[count_++] = event;
    all_day_ += all_day;
  }
  int rows() const { return count_ + (all_day_ > 0) + (all_day_ > 0 && all_day_ < count_); }

  AgendaRow row(int index) const {
    if (index < 0 || index >= rows()) return {};
    if (all_day_) {
      if (index == 0) return {AgendaRowKind::ALL_DAY};
      --index;
      if (all_day_ < count_) {
        if (index == all_day_) return {AgendaRowKind::TIMED};
        if (index > all_day_) --index;
      }
    }
    return {AgendaRowKind::EVENT, events_[index]};
  }

  int clamp_scroll(int position, int viewport, int row_height, int gap) const {
    const int content = rows() * (row_height + gap) - gap;
    return std::clamp(position, 0, std::max(0, content - viewport));
  }

  AgendaRow hit(int offset, int row_height, int gap) const {
    const int step = row_height + gap;
    return offset >= 0 && offset % step < row_height ? row(offset / step) : AgendaRow{};
  }

 private:
  std::array<uint8_t, CompactSnapshot::CAPACITY> events_{};
  uint16_t count_{0}, all_day_{0};
};

struct WeekSpan {
  uint8_t event, first, end;
};

class WeekBand {
 public:
  void clear() { count_ = occupied_ = 0; }
  bool empty() const { return count_ == 0; }
  const WeekSpan *begin() const { return spans_.data(); }
  const WeekSpan *end() const { return begin() + count_; }

  void place(uint8_t event, uint8_t days) {
    for (int first = 0; first < 7;) {
      if (!(days & (1u << first))) {
        ++first;
        continue;
      }
      int end = first + 1;
      while (end < 7 && (days & (1u << end))) ++end;
      const auto run = static_cast<uint8_t>(((1u << end) - 1) ^ ((1u << first) - 1));
      if (end - first >= 2 && !(occupied_ & run)) {
        spans_[count_++] = {event, static_cast<uint8_t>(first), static_cast<uint8_t>(end)};
        occupied_ |= run;
      }
      first = end;
    }
  }

  const WeekSpan *at(int day) const {
    for (const auto &span : *this)
      if (day >= span.first && day < span.end) return &span;
    return nullptr;
  }

 private:
  std::array<WeekSpan, 3> spans_{};
  uint8_t count_{0}, occupied_{0};
};

}  // namespace espcontrol::family_calendar
