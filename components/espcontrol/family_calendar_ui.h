#pragma once

// Native calendar surface, also used by the optional hardware preview.
#include <new>
#include <optional>

#include "family_calendar_agenda.h"
#include "family_calendar_bench.h"
#include "family_calendar_cache.h"
#include "family_calendar_detail.h"
#include "family_calendar_pager.h"
#include "family_calendar_profiles.h"
#include "family_calendar_schedule.h"

namespace espcontrol::family_calendar::ui {

enum class Action : uint8_t { BACK, PREVIOUS, TODAY, NEXT, EARLIER, LATER, VIEWS, FILTER, TOMORROW, ADD, EDIT, DELETE };
enum class Sheet : uint8_t { NONE, FILTER, VIEWS };
enum class ReadState { READY, LOADING, PARTIAL, STALE, UNAVAILABLE };
enum class PreviewState : uint8_t { NONE, PENDING, IN_FLIGHT, READY, UNAVAILABLE };
enum class ReadKind : uint8_t { RANGE, PREVIEW, PAGE };
constexpr int DEFAULT_PANE_TOP = 100, PROFILE_BAR_HEIGHT = 48, ROW_GAP = 6;

struct WeekDay {
  Date date;
  size_t total{0};
  size_t events[4]{};
};

struct VerticalDrag {
  int last_y{0};
  bool tracking{false}, moved{false};

  int distance(int y) {
    const int delta = last_y - y;
    if (!tracking || (!moved && delta > -7 && delta < 7)) return 0;
    moved = true;
    return delta;
  }
};

struct MonthCell {
  uint16_t total{0};
  uint16_t events[2]{};
  bool complete{false};
};

struct Editor;

struct View {
  CompactSnapshot *fixture{nullptr};
  std::optional<CompactEventCache> cache;
  Date today, date, return_date;
  Window window;
  CalendarView mode{CalendarView::DAY};
  CalendarView return_view{CalendarView::DAY};
  const lv_font_t *font{nullptr};
  std::array<std::string_view, MAX_SOURCES> sources;
  char source_names[MAX_SOURCES][97]{};
  CalendarProfiles profiles;
  ProfileFilter filter;
  void *owner{nullptr};
  bool (*input_allowed)(void *){nullptr};
  void (*request_close)(void *){nullptr};
  lv_obj_t *overlay{nullptr}, *heading{nullptr}, *detail{nullptr};
  lv_obj_t *earlier{nullptr}, *later{nullptr}, *read_status{nullptr};
  lv_obj_t *later_label{nullptr}, *today_label{nullptr};
  lv_obj_t *date_grid{nullptr}, *mode_label{nullptr}, *profile_bar{nullptr};
  lv_obj_t *filter_button{nullptr}, *filter_label{nullptr};
  lv_obj_t *tomorrow_button{nullptr}, *detail_panel{nullptr}, *event_text{nullptr};
  std::array<lv_obj_t *, 4> toolbar{};
  std::array<lv_obj_t *, 3> write_actions{};
  Editor *editor{nullptr};
  uint32_t write_connection{0};
  uint8_t write_sources{0}, write_checked{0}, create_sources{0}, edit_sources{0}, delete_sources{0};
  uint8_t profile_sources{0};
  bool profile_refresh_pending{false};
  uint8_t write_probe{MAX_SOURCES};
  lv_timer_t *timeout{nullptr};
  uint32_t request{0}, last_read{0}, read_connection{0};
  uint8_t source_count{0}, source_index{0}, slice{0}, slices_remaining{0};
  uint8_t read_timeouts{0};
  int agenda_scroll{0};
  int64_t agenda_midnight{0};
  EventSelection selection;
  EventPreview preview;
  AgendaPager pager;
  PreviewState preview_state{PreviewState::NONE};
  int pane_top{DEFAULT_PANE_TOP}, pane_bottom{0}, row_height{0}, week_header{0};
  int heading_width{0}, heading_inset{0}, heading_shortcut{0};
  int schedule_top{480}, schedule_scale{60}, schedule_now{-1};
  uint8_t schedule_days{1}, schedule_limit{0}, schedule_band_rows{1};
  VerticalDrag drag;
  bool use_12h{false}, wide_week{false}, wide_toolbar{false}, automatic_view{false}, diagnostics{false};
#ifdef ESPCONTROL_FAMILY_CALENDAR_BENCH
  lv_display_t *bench_display{nullptr};
  uint32_t bench_started{0};
  bool bench_loaded{false}, bench_drawn{false}, bench_reported{false};
#endif
  bool time_valid{true}, monday{true}, wide_detail{false};
  Sheet sheet{Sheet::NONE};
  char heading_text[96]{}, read_status_text[192]{};
  char detail_text[MAX_TITLE_BYTES + MAX_LOCATION_BYTES + MAX_NOTES_BYTES + 330 + MAX_PROFILES * (MAX_PROFILE_NAME_BYTES + 2)]{};
  WeekDay week[7];
  WeekBand week_band;
  DayAgenda agenda;
  MonthCell month[MAX_VIEW_DAYS];
  ScheduleDay schedule[MAX_SLICE_DAYS];
  ScheduleAllDayBand schedule_band;
};

inline void destroy_editor(View &);
inline void open_editor(View &, Action);
inline void update_editor(View &);
inline bool paint_write_controls(View &);

inline View *&active() {
  static View *view = nullptr;
  return view;
}

inline bool accepts_input(const View *view) {
  return view && (!view->input_allowed || view->input_allowed(view->owner));
}

inline const char *view_caption(CalendarView mode) {
  switch (mode) {
    case CalendarView::WEEK: return espcontrol_i18n("Week");
    case CalendarView::MONTH: return espcontrol_i18n("Month");
    case CalendarView::SCHEDULE: return espcontrol_i18n("Schedule");
    default: return espcontrol_i18n("Day");
  }
}

inline bool filtering(const View &view) {
  const auto valid = view.profiles.mask();
  return (view.filter.selected & valid) != valid || !view.filter.unassigned;
}

inline const Profile *display_profile(const View &view, const Event &event) {
  return view.profiles.first(event.profiles & view.filter.selected);
}

inline const char *profile_caption(const View &view, const Event &event, const char *title,
                                   char (&buffer)[MAX_TITLE_BYTES + 33]) {
  const auto *profile = display_profile(view, event);
  const char *tentative = event.tentative ? "? " : "";
  if (!profile) {
    if (!event.tentative) return title;
    std::snprintf(buffer, sizeof(buffer), "%s%s", tentative, title);
    return buffer;
  }
  const auto first = static_cast<unsigned char>(profile->name[0]);
  const int bytes = first < 0x80 ? 1 : first < 0xe0 ? 2 : first < 0xf0 ? 3 : 4;
  std::snprintf(buffer, sizeof(buffer), "[%.*s] %s%s", bytes, profile->name, tentative, title);
  return buffer;
}

template<typename T> T *allocate() {
  void *storage = heap_caps_malloc(sizeof(T), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  return storage ? new (storage) T : nullptr;
}

template<typename T> void release(T *object) {
  if (!object) return;
  object->~T();
  heap_caps_free(object);
}

inline void release_working_buffers(CompactEventCache &cache) {
  const auto buffers = cache.storage();
  cache.set_working_buffers(nullptr, nullptr);
  release(buffers.incoming);
  release(buffers.spare);
}

inline bool allocate_working_buffers(CompactEventCache &cache, bool need_spare) {
  auto buffers = cache.storage();
  if (!buffers.incoming) buffers.incoming = allocate<CompactEventCache::Incoming>();
  if (need_spare && buffers.incoming && !buffers.spare) buffers.spare = allocate<CompactEventCache::Bank>();
  cache.set_working_buffers(buffers.spare, buffers.incoming);
  if (buffers.incoming && (!need_spare || buffers.spare)) return true;
  release_working_buffers(cache);
  return false;
}

inline uint32_t clear_request(View &view) {
  const uint32_t call = view.request;
  view.request = 0;
  view.write_probe = MAX_SOURCES;
  if (view.timeout) {
    lv_timer_del(view.timeout);
    view.timeout = nullptr;
  }
  return call;
}

inline void cancel_request(View &view) {
  const auto call = clear_request(view);
  if (call) ha_cancel_action_response_callback(call, "calendar preview retired");
}

inline void log_memory(const char *stage) {
  constexpr uint32_t internal = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
  constexpr uint32_t external = MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT;
  ESP_LOGI("family_calendar", "%s: heap free=%u min=%u largest=%u, PSRAM free=%u min=%u largest=%u",
           stage, static_cast<unsigned>(heap_caps_get_free_size(internal)),
           static_cast<unsigned>(heap_caps_get_minimum_free_size(internal)),
           static_cast<unsigned>(heap_caps_get_largest_free_block(internal)),
           static_cast<unsigned>(heap_caps_get_free_size(external)),
           static_cast<unsigned>(heap_caps_get_minimum_free_size(external)),
           static_cast<unsigned>(heap_caps_get_largest_free_block(external)));
}

#ifdef ESPCONTROL_FAMILY_CALENDAR_BENCH
inline void bench_refresh_complete(lv_event_t *event) {
  auto *view = static_cast<View *>(lv_event_get_user_data(event));
  if (view != active() || !view->bench_drawn) return;
  view->bench_drawn = false;
  bench::record(bench::Drawing::REFRESH_COMPLETE);
  if (!view->bench_loaded || view->bench_reported) return;
  view->bench_reported = true;
  ESP_LOGI("family_calendar", "Data refresh completed after %u ms, rows=%u",
           static_cast<unsigned>(lv_tick_elaps(view->bench_started)),
           static_cast<unsigned>(view->cache->snapshot().count()));
  log_memory("first data refresh");
}
#endif

inline void retire(View &view) {
  if (active() == &view) active() = nullptr;
  cancel_request(view);
  if (view.overlay) lvgl_flags::set<LV_OBJ_FLAG_HIDDEN>(view.overlay, true);
}

inline CompactEventCache::Bank *destroy(View *view, bool retain_cache = false) {
  CompactEventCache::Bank *saved = nullptr;
#ifdef ESPCONTROL_FAMILY_CALENDAR_BENCH
  if (view->bench_display)
    lv_display_remove_event_cb_with_user_data(view->bench_display, bench_refresh_complete, view);
  bench::record(bench::Calendar::CLOSED);
#endif
  destroy_editor(*view);
  if (view->overlay) lv_obj_del(view->overlay);
  if (view->cache) {
    release_working_buffers(*view->cache);
    auto *published = view->cache->storage().published;
    if (retain_cache && published->window.valid()) saved = published;
    else release(published);
  }
  release(view->fixture);
  const bool diagnostics = view->diagnostics;
  release(view);
  if (diagnostics) log_memory("closed");
  return saved;
}

inline void close() {
  auto *view = active();
  if (!view || !view->diagnostics) return;
  retire(*view);
  control_modal_clear_active(ControlModalKind::FAMILY_CALENDAR);
  destroy(view);
}

inline void format_time(char *out, size_t size, int64_t seconds, bool use_12h) {
  const auto instant = static_cast<time_t>(seconds);
  std::tm local{};
  if (seconds != instant || !localtime_r(&instant, &local)) {
    std::snprintf(out, size, "--:--");
    return;
  }
  format_clock_time_without_suffix(out, size, local.tm_hour, local.tm_min, use_12h);
  if (use_12h) {
    const auto used = std::strlen(out);
    std::snprintf(out + used, size - used, " %s", local.tm_hour < 12 ? "AM" : "PM");
  }
}

inline void populate_fixture(View &view) {
  view.profiles.load("438BE0:Family|B76ED6:School", "");
  Event event;
  event.interval = {view.today.day, view.today.day + 2};
  event.all_day = true;
  event.profiles = 3;
  view.fixture->append(event, "Family visit");
  event.all_day = false;
  constexpr const char *titles[] = {"Swim practice", "School pickup", "Food shop"};
  for (int day = -1; day <= 1; ++day) {
    const auto range = local_day({view.today.day + day}).instants;
    for (int index = 0; index < (day == 0 ? 24 : 3); ++index) {
      const auto start = range.start + 8 * 3600 + index * 1800;
      event.interval = {start, start + (index % 2 == 0 ? 1800 : 3600)};
      event.profiles = index % 3;
      view.fixture->append(event, titles[index % 3]);
    }
  }
  view.fixture->sort();
}

inline ReadState coverage(const View &view, DateRange range, uint8_t step) {
  if (!view.cache) return ReadState::READY;
  size_t expected = 0, loaded = 0, complete = 0, failed = 0;
  for (int day = range.first.day; day < range.end().day; day += step) {
    expected += view.source_count;
    for (uint8_t source = 0; source < view.source_count; ++source) {
      const auto status = view.cache->status({day}, source);
      if (!status.seen) continue;
      ++loaded;
      failed += status.failed;
      complete += !status.failed && !status.partial;
    }
  }
  if (loaded && !ha_api_state_connected()) return ReadState::STALE;
  if (complete == expected) return ReadState::READY;
  if (view.slices_remaining) return ReadState::LOADING;
  if (!loaded) return ReadState::UNAVAILABLE;
  return failed == loaded ? ReadState::STALE : ReadState::PARTIAL;
}

inline DateRange visible_range(const View &view) {
  return view.mode == CalendarView::DAY ? DateRange{view.date, 1} : view.window.range;
}

inline ReadState coverage(const View &view) {
  const auto step = view.cache && view.cache->window() == view.window ? view.window.days_per_slice : 1;
  return coverage(view, visible_range(view), step);
}

inline uint8_t incomplete_day_sources(const View &view) {
  if (!view.cache || view.mode != CalendarView::DAY || view.slices_remaining) return 0;
  uint8_t sources = 0;
  for (uint8_t source = 0; source < view.source_count; ++source) {
    const auto status = view.cache->status(view.date, source);
    if (status.partial && !status.failed && view.filter.matches(view.profiles.sources[source])) sources |= 1u << source;
  }
  return sources;
}

template<typename Visit>
size_t day_rows(const View &view, LocalDay day, size_t offset, size_t limit, Visit visit) {
  if (view.pager.active()) return view.pager.state == AgendaPageState::READY ?
      view.cache->storage().incoming->day_rows(day, view.filter, offset, limit, visit) : 0;
  return view.cache ? view.cache->day_rows(day, view.filter, offset, limit, visit) :
      view.fixture ? view.fixture->day_rows(day, view.filter, offset, limit, visit) : 0;
}

template<typename Visit>
size_t day_rows(const View &view, Date date, size_t offset, size_t limit, Visit visit) {
  return day_rows(view, local_day(date), offset, limit, visit);
}

inline void prepare_week(View &view) {
  const auto first = week_start(view.date, view.monday);
  view.week_band.clear();
  std::array<LocalDay, 7> days;
  for (int column = 0; column < 7; ++column) {
    days[column] = local_day({first.day + column});
    view.week[column].date = days[column].date;
  }
  if (!view.wide_week) {
    for (int column = 0; column < 7; ++column)
      view.week[column].total = day_rows(view, days[column], 0, 0, [](size_t, const Event &, const char *) {});
    return;
  }
  std::array<uint8_t, CompactSnapshot::CAPACITY> membership{};
  for (int column = 0; column < 7; ++column) {
    day_rows(view, days[column], 0, membership.size(), [&](size_t index, const Event &event, const char *) {
      if (event.all_day && event.interval.end - event.interval.start > 1) membership[index] |= 1u << column;
    });
  }
  for (size_t index = 0; index < membership.size(); ++index)
    if (membership[index]) view.week_band.place(static_cast<uint8_t>(index), membership[index]);
  for (int column = 0; column < 7; ++column) {
    auto &day = view.week[column];
    const auto *band = view.week_band.at(column);
    day.total = 0;
    day_rows(view, days[column], 0, membership.size(), [&](size_t index, const Event &, const char *) {
      if (band && index == band->event) return;
      if (day.total < std::size(day.events)) day.events[day.total] = index;
      ++day.total;
    });
  }
}

inline int agenda_header(const View &view) { return view.mode == CalendarView::WEEK ? view.week_header + ROW_GAP : 0; }

inline void prepare_agenda(View &view) {
  view.agenda.clear();
  const auto day = local_day(view.date);
  view.agenda_midnight = day.instants.start;
  day_rows(view, day, 0, CompactSnapshot::CAPACITY,
           [&](size_t index, const Event &event, const char *) { view.agenda.append(index, event.all_day); });
  view.agenda_scroll = view.agenda.clamp_scroll(view.agenda_scroll, view.pane_bottom - view.pane_top - agenda_header(view),
                                                view.row_height, ROW_GAP);
}

inline void prepare_month(View &view) {
  const bool whole_weeks = !view.cache || view.cache->window() == view.window;
  bool complete = false;
  for (int index = 0; index < view.window.range.days; ++index) {
    const Date date{view.window.range.first.day + index};
    auto &cell = view.month[index];
    if (!whole_weeks || index % 7 == 0) complete = coverage(view, {date, 1}, 1) == ReadState::READY;
    size_t shown = 0;
    cell.total = day_rows(view, date, 0, std::size(cell.events),
                         [&](size_t event, const Event &, const char *) { cell.events[shown++] = event; });
    cell.complete = complete;
  }
}

inline void prepare_schedule(View &view) {
  std::array<uint8_t, CompactSnapshot::CAPACITY> all_day_membership{};
  view.schedule_band.clear();
  for (int index = 0; index < view.schedule_days; ++index) {
    auto &timeline = view.schedule[index];
    timeline.count = timeline.all_day = timeline.hidden = 0;
    const auto day = local_day({view.date.day + index});
    timeline.complete = coverage(view, {day.date, 1}, 1) == ReadState::READY;
    day_rows(view, day, 0, all_day_membership.size(), [&](size_t event, const Event &entry, const char *) {
      if (entry.all_day) all_day_membership[event] |= 1u << index;
      timeline.add(day, event, entry);
    });
    timeline.assign_lanes();
  }
  // Reserve room for visible spans before placing one-day events.
  for (const bool spans : {true, false})
    for (size_t event = 0; event < all_day_membership.size(); ++event) {
      const auto days = all_day_membership[event];
      if (days && static_cast<bool>(days & (days - 1)) == spans)
        view.schedule_band.place(static_cast<uint8_t>(event), days, view.schedule_band_rows);
    }
}

inline Window selected_window(const View &view) {
  return view_window(view.date, view.mode, view.monday, view.schedule_days);
}

inline int schedule_header(const View &view) { return (1 + view.schedule_band_rows) * view.row_height; }

inline void scroll_schedule(View &view, int minute) {
  const int viewport = view.pane_bottom - view.pane_top - schedule_header(view);
  const int maximum = MINUTES_PER_DAY - viewport * view.schedule_scale / view.row_height;
  const int top = std::clamp(minute, 0, std::max(0, maximum));
  if (top == view.schedule_top) return;
  view.schedule_top = top;
  lv_obj_invalidate(view.date_grid);
}

inline void center_schedule(View &view) {
  const bool today = view.date.day <= view.today.day && view.today.day < view.date.day + view.schedule_days;
  const int now = today ? local_minute(std::time(nullptr)) : -1;
  view.schedule_now = now;
  scroll_schedule(view, now < 0 ? 8 * 60 : now - 90);
}

inline void format_event_date(char *text, size_t size, Date date) {
  const auto fields = civil_fields(date);
  std::snprintf(text, size, "%d %s %d", fields.day, calendar_month_name(fields.month), fields.year);
}

inline void render_event_text(View &view) {
  const auto &event = view.selection.event;
  const auto dates = event_dates(event, view.date);
  char first[64], last[64];
  format_event_date(first, sizeof(first), dates.first);
  const bool spans = dates.first.day != dates.last.day;
  if (spans) format_event_date(last, sizeof(last), dates.last);
  if (event.all_day) {
    const auto *all_day = espcontrol_i18n("All day");
    if (spans) std::snprintf(view.detail_text, sizeof(view.detail_text), "%s\n\n%s – %s\n%s", view.selection.title, first, last, all_day);
    else std::snprintf(view.detail_text, sizeof(view.detail_text), "%s\n\n%s\n%s", view.selection.title, first, all_day);
  } else {
    char start[16], end[16];
    format_time(start, sizeof(start), event.interval.start, view.use_12h);
    format_time(end, sizeof(end), event.interval.end, view.use_12h);
    if (spans) std::snprintf(view.detail_text, sizeof(view.detail_text), "%s\n\n%s · %s\n%s · %s", view.selection.title, first, start, last, end);
    else std::snprintf(view.detail_text, sizeof(view.detail_text), "%s\n\n%s\n%s – %s", view.selection.title, first, start, end);
  }
  const auto append_line = [&](const char *text) {
    const auto used = std::strlen(view.detail_text);
    if (used + 1 < sizeof(view.detail_text))
      std::snprintf(view.detail_text + used, sizeof(view.detail_text) - used, "\n%s", text);
  };
  if (event.tentative) append_line(espcontrol_i18n("Tentative"));
  for (uint8_t index = 0; index < view.profiles.count; ++index)
    if (event.profiles & (1u << index)) append_line(view.profiles.entries[index].name);
  if (event.source < view.source_count) {
    append_line(view.source_names[event.source]);
    if (!ha_api_state_connected() || !((view.edit_sources | view.delete_sources) & (1u << event.source)))
      append_line(espcontrol_i18n("Read-only"));
  }
  switch (view.preview_state) {
    case PreviewState::NONE: break;
    case PreviewState::PENDING:
    case PreviewState::IN_FLIGHT: append_line(espcontrol_i18n("Loading")); break;
    case PreviewState::UNAVAILABLE: append_line(espcontrol_i18n("Location and notes unavailable")); break;
    case PreviewState::READY:
      if (view.preview.location[0]) {
        append_line("");
        append_line(espcontrol_i18n("Location"));
        append_line(view.preview.location);
      }
      if (view.preview.notes[0]) {
        append_line("");
        append_line(espcontrol_i18n("Notes"));
        append_line(view.preview.notes);
      }
      break;
  }
  lv_label_set_text_static(view.event_text, view.detail_text);
}

inline void render(View &view) {
  const auto date = civil_fields(view.date);
  const bool week = view.mode == CalendarView::WEEK;
  const bool month = view.mode == CalendarView::MONTH;
  const bool schedule = view.mode == CalendarView::SCHEDULE;
  if (week || (schedule && view.schedule_days > 1)) {
    const auto first = week ? week_start(view.date, view.monday) : view.date;
    const auto start = civil_fields(first);
    const auto end = civil_fields({first.day + (week ? 7 : view.schedule_days) - 1});
    if (start.month == end.month && start.year == end.year)
      std::snprintf(view.heading_text, sizeof(view.heading_text), "%d - %d %s %d",
                    start.day, end.day, calendar_month_name(end.month), end.year);
    else std::snprintf(view.heading_text, sizeof(view.heading_text), "%d %s - %d %s %d",
                       start.day, calendar_month_name(start.month), end.day, calendar_month_name(end.month), end.year);
  } else if (month) {
    std::snprintf(view.heading_text, sizeof(view.heading_text), "%s %d", calendar_month_name(date.month), date.year);
  } else format_event_date(view.heading_text, sizeof(view.heading_text), view.date);
  const bool detail_open = view.selection.open;
  const bool calendar_ready = view.time_valid && (view.cache || view.fixture);
  const bool paging = view.pager.active();
  if (view.profile_bar) {
    lvgl_flags::set<LV_OBJ_FLAG_HIDDEN>(view.profile_bar, !calendar_ready || detail_open || paging || view.sheet != Sheet::NONE);
    lv_obj_invalidate(view.profile_bar);
  }
  const bool connected = ha_api_state_connected();
  const bool shortcut = calendar_ready && !paging && !detail_open && view.sheet == Sheet::NONE &&
      view.mode == CalendarView::DAY && view.date.day == view.today.day;
  const bool add_event = paint_write_controls(view);
  if (shortcut) std::snprintf(view.heading_text, sizeof(view.heading_text), "%d %s", date.day, calendar_month_name(date.month));
  const char *heading = view.sheet == Sheet::FILTER ? espcontrol_i18n("Filter") :
      view.sheet == Sheet::VIEWS ? espcontrol_i18n("Calendar views") :
      detail_open ? espcontrol_i18n("Event details") : paging ? view.source_names[view.pager.source] :
      view.time_valid ? view.heading_text : espcontrol_i18n("Family Calendar");
  lv_obj_set_x(view.heading, view.heading_inset + (shortcut ? view.heading_shortcut : 0));
  lv_obj_set_width(view.heading, view.heading_width - (shortcut ? view.heading_shortcut : 0) -
      (add_event && !view.wide_toolbar ? view.heading_shortcut : 0));
  lv_label_set_text_static(view.heading, heading);
  lv_label_set_text_static(view.mode_label, view.sheet == Sheet::VIEWS ? espcontrol_i18n("Done") : view_caption(view.mode));
  lv_label_set_text_static(view.today_label, espcontrol_i18n(paging ? "Source" : "Today"));
  lvgl_flags::set<LV_OBJ_FLAG_HIDDEN>(view.detail_panel, !detail_open);
  for (auto *button : view.toolbar) lvgl_flags::set<LV_OBJ_FLAG_HIDDEN>(button, detail_open);
  if (paging && !detail_open) {
    lvgl_flags::set<LV_OBJ_FLAG_HIDDEN>(view.toolbar[0], !connected || view.pager.index == 0 ||
        view.pager.state == AgendaPageState::LOADING);
    lvgl_flags::set<LV_OBJ_FLAG_HIDDEN>(view.toolbar[1], !connected ||
        (view.pager.source_mask & (view.pager.source_mask - 1)) == 0);
    lvgl_flags::set<LV_OBJ_FLAG_HIDDEN>(view.toolbar[2], !connected || !view.pager.can_advance());
    lvgl_flags::set<LV_OBJ_FLAG_HIDDEN>(view.toolbar[3], true);
  }
  lvgl_flags::set<LV_OBJ_FLAG_HIDDEN>(view.tomorrow_button, !shortcut);
  lvgl_flags::set<LV_OBJ_FLAG_HIDDEN>(view.filter_button, !calendar_ready || detail_open || paging);
  lv_label_set_text_static(view.filter_label, espcontrol_i18n(view.sheet == Sheet::FILTER ? "Done" : "Filter"));
  lv_obj_set_style_border_width(view.filter_button, filtering(view) ? 2 : 0, LV_PART_MAIN);
  if (view.sheet != Sheet::NONE) {
    lv_obj_set_height(view.date_grid, view.pane_bottom - view.pane_top);
    lvgl_flags::set<LV_OBJ_FLAG_HIDDEN>(view.date_grid, false);
    lvgl_flags::set<LV_OBJ_FLAG_HIDDEN>(view.earlier, true);
    lvgl_flags::set<LV_OBJ_FLAG_HIDDEN>(view.later, true);
    lv_label_set_text_static(view.detail, "");
    lv_obj_invalidate(view.date_grid);
    return;
  }
  if (!calendar_ready) {
    lvgl_flags::set<LV_OBJ_FLAG_HIDDEN>(view.date_grid, true);
    lvgl_flags::set<LV_OBJ_FLAG_HIDDEN>(view.earlier, true);
    lvgl_flags::set<LV_OBJ_FLAG_HIDDEN>(view.later, true);
    lv_label_set_text_static(view.detail, espcontrol_i18n(view.time_valid ? "Choose a Home Assistant calendar" :
                                                         "Waiting for time"));
    return;
  }
  const auto state = paging ? (view.pager.state == AgendaPageState::READY ? ReadState::READY : ReadState::LOADING) :
      view.slices_remaining ? ReadState::LOADING : coverage(view);
  const bool agenda = view.mode == CalendarView::DAY || (week && !view.wide_week);
  const bool hide_calendar = detail_open && !view.wide_detail;
  lvgl_flags::set<LV_OBJ_FLAG_HIDDEN>(view.date_grid, hide_calendar);
  if (!hide_calendar) {
    lv_obj_set_height(view.date_grid, view.pane_bottom - view.pane_top);
    if (schedule) prepare_schedule(view);
    else if (month) prepare_month(view);
    else if (week) prepare_week(view);
    if (agenda) prepare_agenda(view);
    lv_obj_invalidate(view.date_grid);
  }
  lvgl_flags::set<LV_OBJ_FLAG_HIDDEN>(view.earlier, detail_open || !schedule || view.schedule_scale == 60);
  const bool can_retry = paging && connected && (view.pager.state == AgendaPageState::UNAVAILABLE ||
      view.pager.state == AgendaPageState::CHANGED);
  const bool more = !paging && connected && incomplete_day_sources(view);
  lv_label_set_text_static(view.later_label, espcontrol_i18n(more ? "More" : can_retry ? "Retry" : "30 min"));
  lvgl_flags::set<LV_OBJ_FLAG_HIDDEN>(view.later, detail_open || (!more && !can_retry && (!schedule || view.schedule_scale == 30)));
  const char *status = "";
  switch (state) {
    case ReadState::READY: break;
    case ReadState::LOADING: status = espcontrol_i18n("Loading"); break;
    case ReadState::PARTIAL: status = espcontrol_i18n("Partial calendar data"); break;
    case ReadState::STALE: {
      status = espcontrol_i18n(ha_api_state_connected() ? "Calendar may be out of date" : "Offline");
      const auto updated = view.cache->last_update(visible_range(view));
      if (updated) {
        char time[16];
        format_time(time, sizeof(time), updated, view.use_12h);
        const auto timestamp = static_cast<time_t>(updated);
        std::tm local{};
        if (localtime_r(&timestamp, &local)) {
          const auto today = civil_fields(view.today);
          if (today.year == local.tm_year + 1900 && today.month == local.tm_mon + 1 && today.day == local.tm_mday)
            std::snprintf(view.read_status_text, sizeof(view.read_status_text), "%s\n%s %s", status, espcontrol_i18n("Last refresh"), time);
          else
            std::snprintf(view.read_status_text, sizeof(view.read_status_text), "%s\n%s %d %s %s", status, espcontrol_i18n("Last refresh"),
                          local.tm_mday, calendar_month_name(local.tm_mon + 1), time);
          status = view.read_status_text;
        }
      }
      break;
    }
    case ReadState::UNAVAILABLE: status = espcontrol_i18n(ha_api_state_connected() ? "Calendar unavailable" : "Offline · date not loaded"); break;
  }
  if (!detail_open && state == ReadState::READY) {
    const bool grid_empty = month ?
        std::none_of(view.month, view.month + view.window.range.days, [](const MonthCell &cell) { return cell.total; }) :
        schedule && std::none_of(view.schedule, view.schedule + view.schedule_days,
            [](const ScheduleDay &day) { return day.count || day.all_day; });
    if (grid_empty) status = espcontrol_i18n(filtering(view) ? "No matching events" : "No events");
  }
  if (view.read_timeouts && ha_api_state_connected() &&
      view.read_connection == ha_read_coordinator().connection_generation())
    status = espcontrol_i18n("Calendar timed out\nCheck action permissions");
  if (paging) {
    switch (view.pager.state) {
      case AgendaPageState::LOADING: status = espcontrol_i18n("Loading"); break;
      case AgendaPageState::UNAVAILABLE: status = espcontrol_i18n(ha_api_state_connected() ? "Calendar unavailable" : "Offline"); break;
      case AgendaPageState::CHANGED: status = espcontrol_i18n("Calendar changed"); break;
      case AgendaPageState::READY:
        if (!connected) status = espcontrol_i18n("Offline");
        else if (view.pager.at_limit()) status = espcontrol_i18n("Calendar limit reached");
        else {
          std::snprintf(view.read_status_text, sizeof(view.read_status_text), "%s %u", espcontrol_i18n("Page"),
                        static_cast<unsigned>(view.pager.index + 1));
          status = view.read_status_text;
        }
        break;
    }
  }
  lv_label_set_text_static(view.read_status, status);
  const bool empty = agenda ? !view.agenda.rows() : week && view.week_band.empty() &&
      std::none_of(std::begin(view.week), std::end(view.week), [](const WeekDay &day) { return day.total != 0; });
  lv_obj_set_y(view.detail, view.pane_top + (week && view.wide_week ? view.week_header + ROW_GAP : agenda_header(view)));
  lv_label_set_text_static(view.detail, !hide_calendar && state == ReadState::READY && empty ?
      espcontrol_i18n(filtering(view) ? "No matching events" : "No events") : "");
}

inline bool format_utc(int64_t seconds, char (&text)[24]) {
  const auto timestamp = static_cast<time_t>(seconds);
  std::tm utc{};
  return seconds == timestamp && gmtime_r(&timestamp, &utc) &&
      std::strftime(text, sizeof(text), "%Y-%m-%dT%H:%M:%SZ", &utc);
}

inline void read_next(View &view, bool navigating = false);

inline void advance_read(View &view) {
  if (++view.source_index == view.source_count && --view.slices_remaining) {
    view.slice = (view.slice + 1) % view.window.slice_count();
    view.source_index = 0;
  }
}

inline void settle_range(View &view) {
  if (view.slices_remaining) return;
  view.last_read = lv_tick_get();
  if (view.cache && !view.pager.active()) release_working_buffers(*view.cache);
}

inline void queue_reads(View &view) {
  if (!view.slices_remaining && view.preview_state != PreviewState::PENDING) return;
  // Leave the native API callback before registering another response.
  view.timeout = lv_timer_create([](lv_timer_t *) {
    if (auto *current = active()) {
      clear_request(*current);
      read_next(*current);
    }
  }, 1, nullptr);
  if (view.timeout) return;
  const bool failed_range = view.slices_remaining != 0;
  while (view.slices_remaining) {
    view.cache->mark_failure(view.window, view.slice, view.source_index);
    advance_read(view);
  }
  if (failed_range) settle_range(view);
  if (view.preview_state == PreviewState::PENDING) {
    view.preview_state = PreviewState::UNAVAILABLE;
    render_event_text(view);
  }
}

inline void finish_read(View &view, bool succeeded) {
  if (!succeeded) view.cache->mark_failure(view.window, view.slice, view.source_index);
  advance_read(view);
  settle_range(view);
  queue_reads(view);
  render(view);
}

inline void finish_preview(View &view, bool succeeded) {
  view.preview_state = succeeded ? PreviewState::READY : PreviewState::UNAVAILABLE;
  if (view.selection.open) render_event_text(view);
  queue_reads(view);
}

inline void accept(uint32_t call, uint32_t connection, ReadKind kind, bool profiled,
                   const esphome::api::ActionResponse &response) {
  auto *view = active();
  if (!view || view->request != call) return;
#ifdef ESPCONTROL_FAMILY_CALENDAR_BENCH
  bench::record(bench::Calendar::REPLY);
#endif
  clear_request(*view);
  bool succeeded = false;
  auto page_state = AgendaPageState::UNAVAILABLE;
  if (response.is_success() && ha_api_state_connected() &&
      connection == ha_read_coordinator().connection_generation()) {
    const auto json = response.get_json();
    const auto *payload = profiled ? json["response"]["events"].as<const char *>() : json["response"].as<const char *>();
    const auto limit = kind == ReadKind::PREVIEW ? MAX_DETAIL_RESPONSE_BYTES :
        kind == ReadKind::PAGE ? MAX_PAGE_RESPONSE_BYTES : MAX_RESPONSE_BYTES;
    const auto size = payload ? strnlen(payload, limit + 1) : 0;
    if (size && size <= limit) {
      if (kind == ReadKind::PAGE) {
        if (view->pager.active() && allocate_working_buffers(*view->cache, false))
          page_state = view->pager.accept({payload, size}, view->profiles.sources[view->pager.source],
                                         *view->cache->storage().incoming);
      } else if (kind == ReadKind::PREVIEW) succeeded = decode_event_preview({payload, size}, view->selection.title, view->preview);
      else if (allocate_working_buffers(*view->cache, true))
        succeeded = view->cache->accept(view->window, view->slice, view->source_index,
                                       view->profiles.sources[view->source_index], {payload, size},
                                       std::time(nullptr)) != Coverage::MALFORMED;
    }
  }
#ifdef ESPCONTROL_FAMILY_CALENDAR_BENCH
  if (kind == ReadKind::RANGE && succeeded) {
    view->bench_loaded = true;
    bench::record(bench::Calendar::DECODED);
  }
#endif
  if (kind == ReadKind::PAGE) {
    view->pager.state = page_state;
    render(*view);
  } else if (kind == ReadKind::PREVIEW) finish_preview(*view, succeeded);
  else finish_read(*view, succeeded);
#ifdef ESPCONTROL_FAMILY_CALENDAR_BENCH
  if (kind == ReadKind::RANGE && succeeded) bench::record(bench::Calendar::UPDATED);
#endif
  if (view->diagnostics) log_memory("action settled");
}

inline bool add_profile_names(esphome::api::HomeassistantActionRequest &request, const CalendarProfiles &profiles,
                              std::string &wire) {
  JsonDocument json;
  auto names = json.to<JsonArray>();
  for (uint8_t index = 0; index < profiles.count; ++index)
    names.add(static_cast<const char *>(profiles.entries[index].name));
  if (json.overflowed() || !serializeJson(json, wire)) return false;
  ha_action_add_data(request, "profile_names", wire.c_str());
  return true;
}

inline bool send_calendar_read(View &view, std::string_view entity, Interval interval, const char *projection,
                               ReadKind kind, bool profiled = false) {
  if (!ha_api_state_connected() || !ha_internal_heap_available("calendar read")) return false;
  char start[24], end[24];
  if (!interval.valid() || !format_utc(interval.start, start) || !format_utc(interval.end, end)) return false;
  // The other dashboard actions use low call-id ranges.
  static uint32_t sequence = 0;
  const uint32_t call = 0x43000000u | (++sequence & 0x00ffffffu);
  esphome::api::HomeassistantActionRequest request;
  std::string names;
  char offset[6];
  const bool page = kind == ReadKind::PAGE;
  if (!ha_action_begin(request, profiled ? "espcontrol_calendar.panel" : "calendar.get_events", false,
                       profiled ? 5 + page : 3, call)) return false;
  request.wants_response = true;
  if (profiled) {
    ha_action_add_data(request, "command", "events");
    if (!add_profile_names(request, view.profiles, names)) return false;
    if (page) {
      std::snprintf(offset, sizeof(offset), "%u", static_cast<unsigned>(view.pager.offset()));
      ha_action_add_data(request, "offset", offset);
    }
  } else {
    ha_set_action_string(request.response_template, projection);
  }
  auto &target = request.data.emplace_back();
  ha_set_action_string(target.key, "entity_id");
  target.value = decltype(target.value)(entity.data(), entity.size());
  ha_action_add_data(request, profiled ? "start" : "start_date_time", start);
  ha_action_add_data(request, profiled ? "end" : "end_date_time", end);
  const auto connection = ha_read_coordinator().connection_generation();
  view.timeout = lv_timer_create([](lv_timer_t *timer) {
    auto *current = active();
    if (!current) return;
    const auto read_kind = static_cast<ReadKind>(reinterpret_cast<uintptr_t>(lv_timer_get_user_data(timer)));
    cancel_request(*current);
    if (read_kind == ReadKind::PAGE) {
      current->pager.state = AgendaPageState::UNAVAILABLE;
      return render(*current);
    }
    if (read_kind == ReadKind::PREVIEW) return finish_preview(*current, false);
    if (ha_api_state_connected() && current->read_connection == ha_read_coordinator().connection_generation())
      current->read_timeouts |= 1u << current->source_index;
    finish_read(*current, false);
  }, 12000, reinterpret_cast<void *>(static_cast<uintptr_t>(kind)));
  if (!view.timeout) return false;
  view.request = call;
  if (!ha_register_action_response_callback(call, [call, connection, kind, profiled](const esphome::api::ActionResponse &response) {
        accept(call, connection, kind, profiled, response);
      }) || !ha_action_send(request)) {
    cancel_request(view);
    return false;
  }
#ifdef ESPCONTROL_FAMILY_CALENDAR_BENCH
  bench::record(bench::Calendar::REQUEST);
#endif
  return true;
}

inline bool send_read(View &view) {
  const auto range = view.window.slice(view.slice);
  return send_calendar_read(view, view.sources[view.source_index], {local_midnight(range.first), local_midnight(range.end())},
                            RESPONSE_TEMPLATE, ReadKind::RANGE, view.profile_sources & (1u << view.source_index));
}

inline bool send_preview(View &view) {
  if (!ha_api_state_connected() || !ha_internal_heap_available("calendar event details")) return false;
  const auto &event = view.selection.event;
  const auto day = local_day(event_dates(event, view.date).first);
  const auto projection = event_preview_template(event);
  return send_calendar_read(view, view.sources[event.source], day.instants, projection.c_str(), ReadKind::PREVIEW);
}

inline void show_agenda_page(View &view) {
  cancel_request(view);
  view.agenda_scroll = 0;
  view.pager.state = AgendaPageState::LOADING;
  const bool profiled = view.profile_sources & (1u << view.pager.source);
  const auto projection = profiled ? std::string{} : agenda_page_template(view.pager.offset());
  if (!send_calendar_read(view, view.sources[view.pager.source], local_day(view.date).instants,
                          projection.c_str(), ReadKind::PAGE, profiled)) view.pager.state = AgendaPageState::UNAVAILABLE;
  render(view);
}

inline void read_next(View &view, bool navigating) {
  if (view.selection.open && view.preview_state == PreviewState::PENDING) {
    view.preview_state = PreviewState::IN_FLIGHT;
    if (send_preview(view)) {
      if (navigating) render(view);
      return;
    }
    view.preview_state = PreviewState::UNAVAILABLE;
    render_event_text(view);
  }
  bool failed = false;
  while (view.slices_remaining) {
    if (!(view.read_timeouts & (1u << view.source_index)) && send_read(view)) break;
    failed = true;
    view.cache->mark_failure(view.window, view.slice, view.source_index);
    advance_read(view);
  }
  settle_range(view);
  if (navigating || failed) render(view);
}

inline void show_range(View &view) {
  if (view.editor) return;
  if (view.pager.active()) {
    view.pager.restart(view.pager.source);
    return show_agenda_page(view);
  }
  view.window = selected_window(view);
  if (view.cache && view.time_valid) {
    if (view.preview_state == PreviewState::IN_FLIGHT) view.preview_state = PreviewState::PENDING;
    cancel_request(view);
    view.read_timeouts = 0;
    view.read_connection = ha_read_coordinator().connection_generation();
    view.last_read = lv_tick_get();
    view.slice = view.window.slice_for(view.date);
    view.source_index = 0;
    view.slices_remaining = view.mode == CalendarView::MONTH ? view.window.slice_count() : 1;
    return read_next(view, true);
  }
  render(view);
}

inline void pager_action(View &view, Action action) {
  auto &pager = view.pager;
  if (action == Action::BACK) {
    cancel_request(view);
    view.agenda_scroll = pager.previous_scroll;
    pager = {};
    release_working_buffers(*view.cache);
    return show_range(view);
  }
  if (!ha_api_state_connected()) return;
  if (action == Action::TODAY) {
    uint8_t source = pager.source;
    do { source = (source + 1) % view.source_count; } while (!(pager.source_mask & (1u << source)));
    pager.restart(source);
  } else if (action == Action::LATER && pager.state != AgendaPageState::LOADING) {
    if (pager.state == AgendaPageState::CHANGED) pager.restart(pager.source);
  } else if (action == Action::NEXT && pager.can_advance()) {
    ++pager.index;
  } else if (action == Action::PREVIOUS && pager.index && pager.state != AgendaPageState::LOADING) {
    --pager.index;
  } else return;
  show_agenda_page(view);
}

inline void on_action(lv_event_t *event) {
  auto *view = active();
  if (!accepts_input(view) || view->editor) return;
  const auto action = static_cast<Action>(reinterpret_cast<uintptr_t>(lv_event_get_user_data(event)));
  if (!view->time_valid && action != Action::BACK) return;
  if (action == Action::ADD || action == Action::EDIT || action == Action::DELETE)
    return open_editor(*view, action);
  if (view->selection.open) {
    if (action != Action::BACK) return;
    const bool preview_pending = view->preview_state == PreviewState::IN_FLIGHT;
    view->selection.open = false;
    view->preview_state = PreviewState::NONE;
    if (preview_pending) {
      cancel_request(*view);
      return read_next(*view, true);
    }
    return render(*view);
  }
  if (view->pager.active()) return pager_action(*view, action);
  if (action == Action::LATER && view->mode == CalendarView::DAY) {
    if (!ha_api_state_connected()) return;
    const auto sources = incomplete_day_sources(*view);
    if (!sources) return;
    view->pager.source_mask = sources;
    view->pager.previous_scroll = view->agenda_scroll;
    uint8_t source = 0;
    while (!(sources & (1u << source))) ++source;
    view->pager.restart(source);
    return show_agenda_page(*view);
  }
  if (action == Action::FILTER || action == Action::VIEWS) {
    if (!view->cache && !view->fixture) return;
    const auto sheet = action == Action::FILTER ? Sheet::FILTER : Sheet::VIEWS;
    view->sheet = view->sheet == sheet ? Sheet::NONE : sheet;
    return render(*view);
  }
  if (view->sheet != Sheet::NONE) {
    view->sheet = Sheet::NONE;
    if (action == Action::BACK) return render(*view);
  }
  if (action == Action::BACK) {
    if (view->return_view == CalendarView::DAY) {
      if (view->request_close) return view->request_close(view->owner);
      return close();
    }
    view->mode = view->return_view;
    view->return_view = CalendarView::DAY;
    view->date = view->return_date;
    view->agenda_scroll = 0;
    if (view->window == selected_window(*view)) return render(*view);
    return show_range(*view);
  }
  const bool schedule = view->mode == CalendarView::SCHEDULE;
  const int step = schedule ? view->schedule_days : view->mode == CalendarView::WEEK ? 7 : 1;
  switch (action) {
    case Action::BACK: break;
    case Action::ADD: case Action::EDIT: case Action::DELETE: break;
    case Action::FILTER: break;
    case Action::VIEWS: break;
    case Action::PREVIOUS:
      view->date = view->mode == CalendarView::MONTH ? move_month(view->date, -1) : Date{view->date.day - step};
      view->agenda_scroll = 0;
      break;
    case Action::TODAY:
      view->date = view->today;
      view->agenda_scroll = 0;
      if (schedule) center_schedule(*view);
      break;
    case Action::TOMORROW:
      view->date = {view->today.day + 1};
      view->agenda_scroll = 0;
      break;
    case Action::NEXT:
      view->date = view->mode == CalendarView::MONTH ? move_month(view->date, 1) : Date{view->date.day + step};
      view->agenda_scroll = 0;
      break;
    case Action::EARLIER:
    case Action::LATER:
      if (schedule) {
        view->schedule_scale = action == Action::EARLIER ? 60 : 30;
        scroll_schedule(*view, view->schedule_top);
      }
      break;
  }
  if (action == Action::EARLIER || action == Action::LATER) render(*view);
  else show_range(*view);
}

inline void open_event(View &view, size_t index) {
  const bool selected = view.pager.active() ? view.selection.select(*view.cache->storage().incoming, index) :
      view.selection.select(view.cache ? view.cache->snapshot() : *view.fixture, index);
  if (!selected) return;
  view.preview = {};
  view.preview_state = view.cache && view.selection.event.source < view.source_count ? PreviewState::PENDING : PreviewState::NONE;
  render_event_text(view);
  render(view);
  lv_obj_scroll_to_y(view.detail_panel, 0, LV_ANIM_OFF);
  if (view.preview_state == PreviewState::PENDING && !view.request && !view.timeout) read_next(view);
}

inline void draw_text(lv_layer_t *layer, const lv_font_t *font, const char *text,
                      lv_area_t area, lv_color_t color, lv_text_align_t alignment) {
  const auto original = layer->_clip_area;
  const lv_area_t clip{std::max(original.x1, area.x1), std::max(original.y1, area.y1),
                       std::min(original.x2, area.x2), std::min(original.y2, area.y2)};
  if (clip.x1 > clip.x2 || clip.y1 > clip.y2) return;
  lv_draw_label_dsc_t label;
  lv_draw_label_dsc_init(&label);
  label.font = font;
  label.text = text;
  label.text_local = 1;
  label.color = color;
  label.align = alignment;
  layer->_clip_area = clip;
  lv_draw_label(layer, &label, &area);
  layer->_clip_area = original;
}

inline void draw_fill(lv_layer_t *layer, const lv_area_t &area, lv_color_t color, int radius = 0) {
  lv_draw_rect_dsc_t rect;
  lv_draw_rect_dsc_init(&rect);
  rect.bg_opa = LV_OPA_COVER;
  rect.bg_color = color;
  rect.radius = radius;
  lv_draw_rect(layer, &rect, &area);
}

inline void draw_event_title(const View &view, lv_layer_t *layer, const Event &event, const char *title,
                             lv_area_t area, lv_color_t colour) {
  const auto *profile = display_profile(view, event);
  if (profile && lv_area_get_width(&area) > 12) {
    draw_fill(layer, {area.x1, area.y1, area.x1 + 2, area.y2}, lv_color_hex(profile->colour));
    area.x1 += 5;
  }
  char caption[MAX_TITLE_BYTES + 33];
  draw_text(layer, view.font, profile_caption(view, event, title, caption), area, colour, LV_TEXT_ALIGN_LEFT);
}

template<typename Snapshot>
void draw_agenda_rows(const View &view, lv_layer_t *layer, const lv_area_t &area, const Snapshot &events) {
  const auto &theme = current_theme();
  const auto foreground = lv_color_hex(theme.text_primary);
  const auto secondary = lv_color_hex(theme.text_muted);
  const auto background = lv_color_hex(theme.surface_primary);
  const int top = area.y1 + agenda_header(view);
  const int step = view.row_height + ROW_GAP;
  const int line = lv_font_get_line_height(view.font);
  for (int index = view.agenda_scroll / step; index < view.agenda.rows(); ++index) {
    const int y = top + index * step - view.agenda_scroll;
    if (y > area.y2) break;
    const auto row = view.agenda.row(index);
    const int text_y = y + (view.row_height - line) / 2;
    const bool visible_text = text_y >= top && text_y + line - 1 <= area.y2;
    const lv_area_t text_area{area.x1 + 10, text_y, area.x2 - 10, text_y + line - 1};
    if (row.kind != AgendaRowKind::EVENT) {
      if (visible_text) draw_text(layer, view.font, espcontrol_i18n(row.kind == AgendaRowKind::ALL_DAY ? "All day" : "Timed events"),
                                 text_area, secondary, LV_TEXT_ALIGN_LEFT);
      continue;
    }
    const int32_t first = std::max(top, y);
    const int32_t last = std::min<int32_t>(area.y2, y + view.row_height - 1);
    if (first > last) continue;
    draw_fill(layer, {area.x1 + 1, first, area.x2 - 1, last}, background, 8);
    const auto &event = events.event(row.event);
    const auto *profile = display_profile(view, event);
    if (profile) draw_fill(layer, {area.x1 + 1, first, area.x1 + 4, last}, lv_color_hex(profile->colour), 2);
    if (!visible_text) continue;
    auto title_area = text_area;
    if (!event.all_day) {
      char time[16], when[24];
      format_time(time, sizeof(time), event.interval.start, view.use_12h);
      const int gutter = view.use_12h ? 120 : 90;
      std::snprintf(when, sizeof(when), "%s%s", event.interval.start < view.agenda_midnight ? "‹ " : "", time);
      draw_text(layer, view.font, when, {text_area.x1, text_y, text_area.x1 + gutter - 3, text_area.y2}, secondary, LV_TEXT_ALIGN_LEFT);
      title_area.x1 += gutter;
    }
    char caption[MAX_TITLE_BYTES + 33];
    draw_text(layer, view.font, profile_caption(view, event, events.title(event), caption), title_area, foreground, LV_TEXT_ALIGN_LEFT);
  }
}

inline int month_header(const View &view) { return lv_font_get_line_height(view.font) + 4; }

inline void draw_agenda(const View &view, lv_layer_t *layer, const lv_area_t &area) {
  if (view.pager.active()) {
    if (view.pager.state == AgendaPageState::READY)
      draw_agenda_rows(view, layer, area, *view.cache->storage().incoming);
    return;
  }
  draw_agenda_rows(view, layer, area, view.cache ? view.cache->snapshot() : *view.fixture);
}

inline const char *weekday_caption(Date date) {
  constexpr const char *days[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
  return espcontrol_i18n(days[weekday(date)]);
}

inline void draw_month(const View &view, lv_layer_t *layer, const lv_area_t &area) {
  const int weeks = view.window.range.days / 7;
  const int width = lv_area_get_width(&area);
  const int line = lv_font_get_line_height(view.font);
  const int first_y = area.y1 + month_header(view);
  const int height = area.y2 + 1 - first_y;
  const auto &theme = current_theme();
  const auto primary = lv_color_hex(theme.text_primary);
  const auto secondary = lv_color_hex(theme.text_muted);
  const auto &events = view.cache ? view.cache->snapshot() : *view.fixture;
  const auto month = civil_fields(view.date).month;
  for (int column = 0; column < 7; ++column) {
    const int left = area.x1 + column * width / 7;
    const int right = area.x1 + (column + 1) * width / 7 - 1;
    draw_text(layer, view.font, weekday_caption({view.window.range.first.day + column}), {left, area.y1, right, first_y - 1},
              secondary, LV_TEXT_ALIGN_CENTER);
    for (int week = 0; week < weeks; ++week) {
      const int index = week * 7 + column;
      const Date date{view.window.range.first.day + index};
      const auto civil = civil_fields(date);
      const auto &cell = view.month[index];
      const int top = first_y + week * height / weeks;
      const int bottom = first_y + (week + 1) * height / weeks - 1;
      const lv_area_t tile{left + 1, top + 1, right - 1, bottom - 1};
      lv_draw_rect_dsc_t background;
      lv_draw_rect_dsc_init(&background);
      background.bg_color = lv_color_hex(date.day == view.date.day ? theme.surface_secondary : theme.surface_primary);
      background.bg_opa = LV_OPA_COVER;
      background.radius = 4;
      if (date.day == view.today.day) {
        background.border_color = primary;
        background.border_opa = LV_OPA_COVER;
        background.border_width = 2;
      }
      lv_draw_rect(layer, &background, &tile);
      char text[12];
      std::snprintf(text, sizeof(text), "%d", civil.day);
      const int y = top + 3;
      const auto color = civil.month == month ? primary : secondary;
      draw_text(layer, view.font, text, {left + 4, y, right - 4, y + line - 1}, color,
                view.wide_week ? LV_TEXT_ALIGN_LEFT : LV_TEXT_ALIGN_CENTER);
      if (!cell.total) continue;
      const int lines = (bottom - y + 1) / line - 1;
      if (!view.wide_week || lines < 1) {
        if (lines >= 1 && cell.complete) {
          std::snprintf(text, sizeof(text), "%u", static_cast<unsigned>(cell.total));
          draw_text(layer, view.font, text, {left + 4, y + line, right - 4, bottom}, secondary, LV_TEXT_ALIGN_CENTER);
        } else {
          lv_draw_rect_dsc_t dot;
          lv_draw_rect_dsc_init(&dot);
          dot.bg_opa = LV_OPA_COVER;
          dot.bg_color = color;
          dot.radius = 2;
          const int center = (left + right) / 2;
          const lv_area_t marker{center - 2, bottom - 6, center + 2, bottom - 2};
          lv_draw_rect(layer, &dot, &marker);
        }
        continue;
      }
      const int titles = std::min<int>(cell.total, std::min<int>(std::size(cell.events), lines));
      for (int row = 0; row < titles; ++row) {
        const int row_y = y + (row + 1) * line;
        const auto &event = events.event(cell.events[row]);
        draw_event_title(view, layer, event, events.title(event),
                         {left + 4, row_y, right - 4, row_y + line - 1}, color);
      }
      if (cell.total > titles || !cell.complete) {
        if (cell.complete) std::snprintf(text, sizeof(text), "+%d", cell.total - titles);
        else std::snprintf(text, sizeof(text), "%s", "…");
        draw_text(layer, view.font, text, {left + 4, y, right - 4, y + line - 1}, secondary, LV_TEXT_ALIGN_RIGHT);
      }
    }
  }
}

inline int schedule_gutter(const View &view) { return view.use_12h ? 104 : 74; }

inline uint32_t calendar_tint(uint32_t background, uint32_t colour, unsigned weight) {
  const auto channel = [&](unsigned shift) {
    return ((((background >> shift) & 255u) * (100 - weight) + ((colour >> shift) & 255u) * weight) / 100) << shift;
  };
  return channel(16) | channel(8) | channel(0);
}

inline int minute_y(const View &view, int minute, const lv_area_t &area) {
  return area.y1 + schedule_header(view) + (minute - view.schedule_top) * view.row_height / view.schedule_scale;
}

inline lv_area_t schedule_column(const View &view, const lv_area_t &area, int index) {
  const int start = area.x1 + schedule_gutter(view);
  const int width = area.x2 + 1 - start;
  return {start + index * width / view.schedule_days, area.y1,
          start + (index + 1) * width / view.schedule_days - 1, area.y2};
}

inline bool schedule_box(const View &view, const lv_area_t &column, const ScheduleBlock &block,
                         lv_area_t &box) {
  const int top = column.y1 + schedule_header(view);
  const int start = minute_y(view, block.start, column);
  const int end = std::max(start + 1, minute_y(view, block.end, column)) - 1;
  if (end < top || start > column.y2) return false;
  const int width = lv_area_get_width(&column) - 10;
  const bool crowded = block.lane == SCHEDULE_LANES;
  box = {crowded ? column.x2 - 8 : column.x1 + 3 + block.lane * width / block.lanes,
         std::max(start, top),
         crowded ? column.x2 - 1 : column.x1 + (block.lane + 1) * width / block.lanes,
         std::min<int32_t>(end, column.y2)};
  return true;
}

inline lv_area_t schedule_span_box(const View &view, const lv_area_t &area, const ScheduleSpan &span) {
  const auto first = schedule_column(view, area, span.first);
  const auto last = schedule_column(view, area, span.end - 1);
  const int top = area.y1 + (1 + span.lane) * view.row_height + 1;
  return {first.x1 + 4, top, last.x2 - 4, top + view.row_height - 3};
}

inline void draw_schedule_card(const View &view, lv_layer_t *layer, const lv_area_t &box, const Event &event,
                               const char *title, bool before, bool after) {
  const auto &theme = current_theme();
  const auto *profile = display_profile(view, event);
  const auto base = theme.surface_card;
  const auto rgb = profile ? calendar_tint(base, profile->colour, 42) : theme.control_neutral;
  const auto text = lv_color_hex(display_relative_luminance(rgb) >= 179000 ? 0x101617 : 0xFFFFFF);
  const auto marker = lv_color_hex(profile ? profile->colour : theme.text_muted);
  draw_fill(layer, box, lv_color_hex(rgb), 8);
  if (lv_area_get_height(&box) >= 6) {
    if (before) draw_fill(layer, {box.x1 + 5, box.y1 + 2, box.x2 - 5, box.y1 + 3}, marker, 1);
    if (after) draw_fill(layer, {box.x1 + 5, box.y2 - 3, box.x2 - 5, box.y2 - 2}, marker, 1);
  }
  const int line = lv_font_get_line_height(view.font);
  if (lv_area_get_height(&box) < line + 4 || lv_area_get_width(&box) < 24) return;
  const int top = box.y1 + 3;
  const int left = box.x1 + 7;
  int right = box.x2 - 5;
  const uint8_t profiles = event.profiles;
  if ((profiles & (profiles - 1)) && lv_area_get_width(&box) >= 110) {
    for (uint8_t index = 0, displayed = 0; index < view.profiles.count && displayed < 3; ++index) {
      if (!(profiles & (1u << index))) continue;
      draw_fill(layer, {right - 6, top + 5, right, top + 11}, lv_color_hex(view.profiles.entries[index].colour), 3);
      right -= 9;
      ++displayed;
    }
  }
  char caption[MAX_TITLE_BYTES + 8];
  std::snprintf(caption, sizeof(caption), "%s%s", event.tentative ? "? " : "", title);
  const bool has_time = !event.all_day && lv_area_get_height(&box) >= line * 2 + 6;
  const int title_height = lv_area_get_height(&box) >= line * 3 + 6 && lv_area_get_width(&box) < 140 ? 2 * line : line;
  draw_text(layer, view.font, caption, {left, top, right, has_time ? top + title_height - 1 : box.y2 - 2},
            text, LV_TEXT_ALIGN_LEFT);
  if (has_time) {
    char first[20], last[20];
    format_time(first, sizeof(first), event.interval.start, view.use_12h);
    format_time(last, sizeof(last), event.interval.end, view.use_12h);
    std::snprintf(caption, sizeof(caption), "%s - %s", first, last);
    draw_text(layer, view.font, lv_area_get_width(&box) >= (view.use_12h ? 172 : 120) ? caption : first,
              {left, top + title_height, box.x2 - 5, top + title_height + line - 1}, text, LV_TEXT_ALIGN_LEFT);
  }
}

inline void draw_schedule(const View &view, lv_layer_t *layer, const lv_area_t &area) {
  const auto &theme = current_theme();
  const auto text = lv_color_hex(theme.text_primary);
  const auto muted = lv_color_hex(theme.text_muted);
  const auto divider = lv_color_hex(calendar_tint(theme.surface_secondary, theme.border, 60));
  const auto bg = lv_color_hex(theme.surface_secondary);
  const auto block_bg = lv_color_hex(theme.surface_secondary);
  const auto &events = view.cache ? view.cache->snapshot() : *view.fixture;
  const int first_y = area.y1 + schedule_header(view);
  const int line = lv_font_get_line_height(view.font);
  const int scale = view.schedule_scale;
  const int first_hour = (view.schedule_top + scale - 1) / scale * scale;
  char caption[64];
  draw_fill(layer, area, bg);
  draw_fill(layer, {area.x1, first_y - 1, area.x2, first_y - 1}, divider);
  draw_text(layer, view.font, espcontrol_i18n("All day"),
            {area.x1, area.y1 + view.row_height + 3, area.x1 + schedule_gutter(view) - 2, first_y - 2},
            muted, LV_TEXT_ALIGN_LEFT);
  for (int minute = first_hour; minute < MINUTES_PER_DAY; minute += scale) {
    const int y = minute_y(view, minute, area);
    if (y > area.y2) break;
    draw_fill(layer, {area.x1 + schedule_gutter(view), y, area.x2, y}, divider);
    format_clock_time_without_suffix(caption, sizeof(caption), minute / 60, minute % 60, view.use_12h);
    if (view.use_12h) {
      const auto used = std::strlen(caption);
      std::snprintf(caption + used, sizeof(caption) - used, " %s", minute < 720 ? "AM" : "PM");
    }
    draw_text(layer, view.font, caption,
              {area.x1, y, area.x1 + schedule_gutter(view) - 2, std::min<int32_t>(area.y2, y + line - 1)},
              muted, LV_TEXT_ALIGN_LEFT);
  }
  for (int index = 0; index < view.schedule_days; ++index) {
    const auto column = schedule_column(view, area, index);
    const Date date{view.date.day + index};
    const auto &day = view.schedule[index];
    const bool today = date.day == view.today.day;
    draw_fill(layer, {column.x1, column.y1, column.x1, column.y2}, divider);
    if (today) draw_fill(layer, {column.x1 + 2, column.y1 + 2, column.x2 - 2, column.y1 + view.row_height - 2}, block_bg, 5);
    unsigned hidden = day.hidden + day.all_day - view.schedule_band.visible(index);
    for (uint8_t entry = 0; entry < day.count; ++entry) {
      const auto &block = day.blocks[entry];
      hidden += block.lane < SCHEDULE_LANES && (block.end - block.start) * view.row_height / scale < 44;
    }
    const char *weekday = weekday_caption(date);
    const int date_number = civil_fields(date).day;
    if (hidden && day.complete)
      std::snprintf(caption, sizeof(caption), "%s %d  +%u", weekday, date_number, hidden);
    else std::snprintf(caption, sizeof(caption), "%s %d%s", weekday, date_number, day.complete ? "" : "  …");
    draw_text(layer, view.font, caption, {column.x1 + 8, column.y1 + 4, column.x2 - 3, column.y1 + view.row_height - 2},
              text, LV_TEXT_ALIGN_LEFT);
    for (uint8_t entry = 0; entry < day.count; ++entry) {
      const auto &block = day.blocks[entry];
      lv_area_t box;
      if (!schedule_box(view, column, block, box)) continue;
      if (block.lane == SCHEDULE_LANES) {
        draw_fill(layer, box, muted, 3);
        continue;
      }
      const auto &event = events.event(block.index);
      draw_schedule_card(view, layer, box, event, events.title(event),
                         block.continues_before && box.y1 == first_y,
                         block.continues_after && box.y2 < area.y2 && minute_y(view, MINUTES_PER_DAY, area) <= area.y2);
    }
    if (today && view.schedule_now >= view.schedule_top) {
      const int y = minute_y(view, view.schedule_now, area);
      if (y <= area.y2) draw_fill(layer, {column.x1, y, column.x2, std::min<int32_t>(y + 1, area.y2)}, lv_color_hex(0x168C95));
    }
  }
  for (const auto &span : view.schedule_band) {
    const auto &event = events.event(span.event);
    draw_schedule_card(view, layer, schedule_span_box(view, area, span), event, events.title(event),
                       event.interval.start < view.date.day + span.first, event.interval.end > view.date.day + span.end);
  }
}

inline void update_schedule_clock(View &view, int minute) {
  if (view.mode != CalendarView::SCHEDULE || view.schedule_now == minute) return;
  const int index = view.today.day - view.date.day;
  const int previous = view.schedule_now;
  view.schedule_now = minute;
  if (index < 0 || index >= view.schedule_days || view.selection.open || view.sheet != Sheet::NONE) return;
  lv_area_t area;
  lv_obj_get_coords(view.date_grid, &area);
  const auto column = schedule_column(view, area, index);
  for (const int value : {previous, minute}) {
    if (value < view.schedule_top) continue;
    const int y = minute_y(view, value, area);
    if (y <= area.y2) {
      const lv_area_t line{column.x1, y, column.x2, std::min<int32_t>(y + 1, area.y2)};
      lv_obj_invalidate_area(view.date_grid, &line);
    }
  }
}

constexpr CalendarView VIEW_CHOICES[] = {CalendarView::DAY, CalendarView::WEEK, CalendarView::MONTH, CalendarView::SCHEDULE};

inline int sheet_choices(const View &view) {
  return view.sheet == Sheet::VIEWS ? std::size(VIEW_CHOICES) : view.profiles.count + 3;
}

inline int sheet_tile_height(const View &view, const lv_area_t &area) {
  return std::min<int>(view.row_height + ROW_GAP, lv_area_get_height(&area) / ((sheet_choices(view) + 1) / 2));
}

inline void draw_sheet(const View &view, lv_layer_t *layer, const lv_area_t &area) {
  const auto &theme = current_theme();
  const int width = lv_area_get_width(&area);
  const int height = sheet_tile_height(view, area);
  const int line = lv_font_get_line_height(view.font);
  const bool choosing_view = view.sheet == Sheet::VIEWS;
  for (int tile = 0; tile < sheet_choices(view); ++tile) {
    const int column = tile % 2;
    const int left = area.x1 + column * width / 2;
    const int right = area.x1 + (column + 1) * width / 2 - 1;
    const int y = area.y1 + tile / 2 * height;
    const bool unassigned = tile == view.profiles.count + 2;
    const bool profile = !choosing_view && tile >= 2 && !unassigned;
    const bool selected = choosing_view ? view.mode == VIEW_CHOICES[tile] : unassigned ? view.filter.unassigned :
        profile && (view.filter.selected & (1u << (tile - 2)));
    const auto colour = lv_color_hex(profile ? view.profiles.entries[tile - 2].colour : theme.text_muted);
    const lv_area_t box{left + 3, y + 3, right - 3, y + height - 3};
    lv_draw_rect_dsc_t background;
    lv_draw_rect_dsc_init(&background);
    background.bg_opa = LV_OPA_COVER;
    background.bg_color = lv_color_hex(selected ? theme.surface_secondary : theme.surface_primary);
    background.radius = 7;
    if (selected) {
      background.border_opa = LV_OPA_COVER;
      background.border_width = 2;
      background.border_color = lv_color_hex(theme.text_primary);
    }
    lv_draw_rect(layer, &background, &box);
    const int top = y + (height - line) / 2;
    const bool dot = !choosing_view && tile >= 2;
    if (dot) draw_fill(layer, {left + 12, top + (line - 10) / 2, left + 21, top + (line + 10) / 2}, colour, 4);
    const char *name = choosing_view ? view_caption(VIEW_CHOICES[tile]) :
        tile == 0 ? espcontrol_i18n("Show all") : tile == 1 ? espcontrol_i18n("Refresh") :
        unassigned ? espcontrol_i18n("Unassigned") : view.profiles.entries[tile - 2].name;
    draw_text(layer, view.font, name, {left + (dot ? 28 : 8), top, right - 8, top + line - 1},
              lv_color_hex(theme.text_primary), dot ? LV_TEXT_ALIGN_LEFT : LV_TEXT_ALIGN_CENTER);
  }
}

inline void draw_grid(lv_event_t *event) {
  auto &view = *static_cast<View *>(lv_event_get_user_data(event));
#ifdef ESPCONTROL_FAMILY_CALENDAR_BENCH
  struct DrawTrace {
    View &view;
    ~DrawTrace() {
      view.bench_drawn = true;
      bench::record(bench::Drawing::QUEUED);
    }
  } trace{view};
  bench::record(bench::Drawing::DRAWING);
#endif
  auto *layer = lv_event_get_layer(event);
  lv_area_t area;
  lv_obj_get_coords(view.date_grid, &area);
  if (view.sheet != Sheet::NONE) return draw_sheet(view, layer, area);
  if (view.mode == CalendarView::DAY) return draw_agenda(view, layer, area);
  if (view.mode == CalendarView::SCHEDULE) return draw_schedule(view, layer, area);
  if (view.mode == CalendarView::MONTH) return draw_month(view, layer, area);
  const int width = lv_area_get_width(&area);
  const auto &theme = current_theme();
  const auto text_color = lv_color_hex(theme.text_primary);
  const auto &events = view.cache ? view.cache->snapshot() : *view.fixture;
  const int band = view.week_band.empty() ? 0 : view.row_height;
  const int rows_top = area.y1 + view.week_header + band;
  for (int column = 0; column < 7; ++column) {
    const auto &day = view.week[column];
    const int left = area.x1 + column * width / 7;
    const int right = area.x1 + (column + 1) * width / 7 - 1;
    const bool selected = view.date.day == day.date.day;
    lv_area_t header{left + 1, area.y1, right - 1, area.y1 + view.week_header - 1};
    lv_draw_rect_dsc_t background;
    lv_draw_rect_dsc_init(&background);
    background.bg_color = lv_color_hex(selected ? theme.surface_secondary : theme.surface_primary);
    background.bg_opa = LV_OPA_COVER;
    background.radius = 6;
    if (day.date.day == view.today.day) {
      background.border_color = lv_color_hex(theme.text_primary);
      background.border_opa = LV_OPA_COVER;
      background.border_width = 2;
    }
    lv_draw_rect(layer, &background, &header);
    char text[40];
    std::snprintf(text, sizeof(text), "%s%s%d", weekday_caption(day.date),
                  view.wide_week ? " " : "\n", civil_fields(day.date).day);
    header.y1 += 3;
    draw_text(layer, view.font, text, header, text_color, LV_TEXT_ALIGN_CENTER);
    if (!view.wide_week) {
      if (day.total) {
        const int middle = (left + right) / 2;
        const lv_area_t marker{middle - 2, header.y2 - 4, middle + 2, header.y2};
        lv_draw_rect_dsc_t dot;
        lv_draw_rect_dsc_init(&dot);
        dot.bg_color = text_color;
        dot.bg_opa = LV_OPA_COVER;
        dot.radius = 2;
        lv_draw_rect(layer, &dot, &marker);
      }
      continue;
    }
    const auto count = std::min(day.total, std::size(day.events) - (band ? 1u : 0u));
    for (size_t row = 0; row < count; ++row) {
      const int top = rows_top + row * view.row_height;
      const lv_area_t box{left + 4, top + 2, right - 4, top + view.row_height - 2};
      const auto &entry = events.event(day.events[row]);
      const char *title = events.title(entry);
      char wide_text[MAX_TITLE_BYTES + 24];
      if (!entry.all_day) {
        char time[16];
        format_time(time, sizeof(time), entry.interval.start, view.use_12h);
        std::snprintf(wide_text, sizeof(wide_text), "%s %s", time, title);
        title = wide_text;
      }
      draw_event_title(view, layer, entry, title, box, text_color);
    }
    if (day.total > count) {
      const int top = rows_top + count * view.row_height;
      const auto state = coverage(view);
      if (state == ReadState::READY) std::snprintf(text, sizeof(text), "+%zu", day.total - count);
      else std::snprintf(text, sizeof(text), "%s", "…");
      draw_text(layer, view.font, text, {left + 4, top + 2, right - 4, top + view.row_height - 2},
                text_color, LV_TEXT_ALIGN_LEFT);
    }
  }
  if (!view.wide_week) return draw_agenda(view, layer, area);
  const int top = area.y1 + view.week_header;
  for (const auto &span : view.week_band) {
    const int left = area.x1 + span.first * width / 7;
    const int right = area.x1 + span.end * width / 7 - 1;
    draw_fill(layer, {left + 2, top + 3, right - 2, top + band - 3}, lv_color_hex(theme.surface_secondary), 6);
    const auto &entry = events.event(span.event);
    draw_event_title(view, layer, entry, events.title(entry), {left + 8, top + 5, right - 8, top + band - 4}, text_color);
  }
}

inline void drill_to_day(View &view, Date date, bool cached) {
  view.return_view = view.mode;
  view.return_date = view.date;
  view.date = date;
  view.mode = CalendarView::DAY;
  view.agenda_scroll = 0;
  if (cached) render(view);
  else show_range(view);
}

inline void on_schedule_touch(View &view, lv_event_code_t code, lv_point_t touch, const lv_area_t &area) {
  if (code == LV_EVENT_PRESSED) {
    view.drag = {static_cast<int>(touch.y), touch.y >= area.y1 + schedule_header(view), false};
    return;
  }
  if (code == LV_EVENT_PRESSING) {
    const int delta = view.drag.distance(touch.y) * view.schedule_scale / view.row_height;
    if (!delta) return;
    view.drag.last_y = touch.y;
    return scroll_schedule(view, view.schedule_top + delta);
  }
  if (code != LV_EVENT_RELEASED || view.drag.moved || touch.y < area.y1 || touch.y > area.y2) return;
  const int index = grid_index_at(touch.x - area.x1 - schedule_gutter(view),
                                 lv_area_get_width(&area) - schedule_gutter(view), view.schedule_days);
  if (index < 0) return;
  const Date date{view.date.day + index};
  const auto &day = view.schedule[index];
  const auto open_day = [&] { drill_to_day(view, date, coverage(view, {date, 1}, 1) == ReadState::READY); };
  if (touch.y < area.y1 + view.row_height) return open_day();
  if (touch.y < area.y1 + schedule_header(view)) {
    const int lane = (touch.y - area.y1) / view.row_height - 1;
    if (const auto *span = view.schedule_band.at(index, lane)) {
      const auto box = schedule_span_box(view, area, *span);
      if (touch.x >= box.x1 && touch.x <= box.x2 && touch.y >= box.y1 && touch.y <= box.y2)
        return open_event(view, span->event);
    }
    return open_day();
  }
  const auto column = schedule_column(view, area, index);
  for (int entry = day.count - 1; entry >= 0; --entry) {
    const auto &block = day.blocks[entry];
    lv_area_t box;
    if (!schedule_box(view, column, block, box) || touch.x < box.x1 || touch.x > box.x2 ||
        touch.y < box.y1 || touch.y > box.y2) continue;
    if (block.lane == SCHEDULE_LANES || lv_area_get_height(&box) < 44) return open_day();
    return open_event(view, block.index);
  }
}

inline void on_agenda_touch(View &view, lv_event_code_t code, lv_point_t touch, const lv_area_t &area) {
  const int top = area.y1 + agenda_header(view);
  if (code == LV_EVENT_PRESSED) {
    view.drag = {static_cast<int>(touch.y), touch.y >= top, false};
    return;
  }
  if (code == LV_EVENT_PRESSING) {
    const int delta = view.drag.distance(touch.y);
    if (!delta) return;
    view.drag.last_y = touch.y;
    const int target = view.agenda.clamp_scroll(view.agenda_scroll + delta, area.y2 - top + 1, view.row_height, ROW_GAP);
    if (target == view.agenda_scroll) return;
    view.agenda_scroll = target;
    lv_obj_invalidate(view.date_grid);
    return;
  }
  if (code != LV_EVENT_RELEASED || view.drag.moved || !view.drag.tracking || touch.x < area.x1 || touch.x > area.x2 ||
      touch.y < top || touch.y > area.y2) return;
  const auto row = view.agenda.hit(touch.y - top + view.agenda_scroll, view.row_height, ROW_GAP);
  if (row.kind == AgendaRowKind::EVENT) open_event(view, row.event);
}

inline void on_grid(lv_event_t *event) {
  auto &view = *static_cast<View *>(lv_event_get_user_data(event));
  auto *input = lv_indev_get_act();
  if (!input || active() != &view || !accepts_input(&view) || view.selection.open || view.editor) return;
  lv_point_t touch;
  lv_indev_get_point(input, &touch);
  lv_area_t area;
  lv_obj_get_coords(view.date_grid, &area);
  const auto code = lv_event_get_code(event);
  if (view.sheet != Sheet::NONE) {
    if (code != LV_EVENT_PRESSED || touch.y < area.y1 || touch.y > area.y2) return;
    const int column = grid_index_at(touch.x - area.x1, lv_area_get_width(&area), 2);
    const int height = sheet_tile_height(view, area);
    if (column < 0 || height <= 0) return;
    const int tile = 2 * ((touch.y - area.y1) / height) + column;
    if (tile >= sheet_choices(view)) return;
    consume_navigation_touch(view.date_grid);
    if (view.sheet == Sheet::VIEWS) {
      view.sheet = Sheet::NONE;
      const auto mode = VIEW_CHOICES[tile];
      if (mode == view.mode) return render(view);
      view.mode = mode;
      view.return_view = CalendarView::DAY;
      view.agenda_scroll = 0;
      if (mode == CalendarView::SCHEDULE) center_schedule(view);
      return show_range(view);
    }
    if (tile == 1) {
      view.sheet = Sheet::NONE;
      return view.slices_remaining ? render(view) : show_range(view);
    }
    if (tile == 0) view.filter = {};
    else if (tile == view.profiles.count + 2) view.filter.unassigned = !view.filter.unassigned;
    else view.filter.selected ^= 1u << (tile - 2);
    view.agenda_scroll = 0;
    return render(view);
  }
  if (view.mode == CalendarView::SCHEDULE) return on_schedule_touch(view, code, touch, area);
  if (view.mode == CalendarView::DAY || (view.mode == CalendarView::WEEK && !view.wide_week &&
      (code != LV_EVENT_PRESSED || touch.y >= area.y1 + agenda_header(view))))
    return on_agenda_touch(view, code, touch, area);
  if (code != LV_EVENT_PRESSED) return;
  if (touch.x < area.x1 || touch.x > area.x2 || touch.y < area.y1 || touch.y > area.y2) return;
  const int column = week_column_at(touch.x - area.x1, lv_area_get_width(&area));
  if (column < 0) return;
  if (view.mode == CalendarView::MONTH) {
    const int header = month_header(view);
    const int week = grid_index_at(touch.y - area.y1 - header, lv_area_get_height(&area) - header,
                                   view.window.range.days / 7);
    if (week < 0) return;
    consume_navigation_touch(view.date_grid);
    const int index = week * 7 + column;
    return drill_to_day(view, {view.window.range.first.day + index}, view.month[index].complete);
  }
  consume_navigation_touch(view.date_grid);
  const auto &day = view.week[column];
  if (view.wide_week) {
    const int y = touch.y - area.y1 - view.week_header;
    const auto open_day = [&] { drill_to_day(view, day.date, coverage(view, {day.date, 1}, 1) == ReadState::READY); };
    if (y < 0) return open_day();
    const int band = view.week_band.empty() ? 0 : view.row_height;
    if (y < band) {
      if (const auto *span = view.week_band.at(column)) open_event(view, span->event);
      return;
    }
    const auto row = static_cast<size_t>((y - band) / view.row_height);
    const auto limit = std::size(day.events) - (band ? 1u : 0u);
    if (row == limit && day.total > row) return open_day();
    if (row < std::min(day.total, limit)) return open_event(view, day.events[row]);
    return;
  }
  view.date = day.date;
  view.agenda_scroll = 0;
  view.drag = {};
  render(view);
}

inline void draw_profile_bar(lv_event_t *event) {
  const auto &view = *static_cast<View *>(lv_event_get_user_data(event));
  const auto &theme = current_theme();
  auto *layer = lv_event_get_layer(event);
  lv_area_t area;
  lv_obj_get_coords(view.profile_bar, &area);
  const int count = view.profiles.count + 2;
  const int width = lv_area_get_width(&area);
  const int line = lv_font_get_line_height(view.font);
  for (int chip = 0; chip < count; ++chip) {
    const bool all = chip == 0;
    const bool unassigned = chip == count - 1;
    const auto *profile = all || unassigned ? nullptr : &view.profiles.entries[chip - 1];
    const bool selected = all ? !filtering(view) : unassigned ? view.filter.unassigned :
        (view.filter.selected & (1u << (chip - 1))) != 0;
    const auto colour = profile ? profile->colour : theme.text_muted;
    const int left = area.x1 + chip * width / count + 3;
    const int right = area.x1 + (chip + 1) * width / count - 4;
    const auto colour_fill = selected ? calendar_tint(theme.surface_card, colour, all ? 12 : 24) : theme.control_neutral;
    draw_fill(layer, {left, area.y1 + 4, right, area.y2 - 4}, lv_color_hex(colour_fill), 14);
    const int top = area.y1 + (lv_area_get_height(&area) - line) / 2;
    if (profile)
      draw_fill(layer, {left + 8, top + (line - 8) / 2, left + 15, top + (line + 7) / 2},
                lv_color_hex(selected ? colour : theme.text_muted), 4);
    const auto *caption = all ? espcontrol_i18n("Show all") : unassigned ? espcontrol_i18n("Unassigned") : profile->name;
    const auto ink = display_relative_luminance(colour_fill) >= 179000 ? 0x101617 : 0xFFFFFF;
    draw_text(layer, view.font, caption,
              {left + (profile ? 20 : 6), top, right - 5, top + line - 1}, lv_color_hex(ink),
              profile ? LV_TEXT_ALIGN_LEFT : LV_TEXT_ALIGN_CENTER);
  }
}

inline void on_profile_bar(lv_event_t *event) {
  auto &view = *static_cast<View *>(lv_event_get_user_data(event));
  auto *input = lv_indev_get_act();
  if (!input || !accepts_input(&view) || view.editor || view.selection.open || view.pager.active() ||
      view.sheet != Sheet::NONE) return;
  lv_point_t touch;
  lv_indev_get_point(input, &touch);
  lv_area_t area;
  lv_obj_get_coords(view.profile_bar, &area);
  const int chip = grid_index_at(touch.x - area.x1, lv_area_get_width(&area), view.profiles.count + 2);
  if (chip < 0 || touch.y < area.y1 || touch.y > area.y2) return;
  consume_navigation_touch(view.profile_bar);
  if (chip == 0) view.filter = {};
  else if (chip == view.profiles.count + 1) view.filter.unassigned = !view.filter.unassigned;
  else view.filter.selected ^= 1u << (chip - 1);
  view.agenda_scroll = 0;
  render(view);
}

inline lv_obj_t *label(View &view, lv_obj_t *parent, int width) {
  auto *obj = lv_label_create(parent);
  if (!obj) return nullptr;
  lv_obj_set_width(obj, width);
  lv_obj_set_style_text_font(obj, view.font, LV_PART_MAIN);
  lv_obj_set_style_text_color(obj, lv_color_hex(current_theme().text_primary), LV_PART_MAIN);
  return obj;
}

inline lv_obj_t *make_button(View &view, int left, int top, int width, int height) {
  auto *obj = lv_btn_create(view.overlay);
  if (!obj) return nullptr;
  lv_obj_set_pos(obj, left, top);
  lv_obj_set_size(obj, width, height);
  lv_obj_set_style_bg_color(obj, lv_color_hex(view.wide_toolbar ? current_theme().surface_sensor :
                                                                 current_theme().surface_primary), LV_PART_MAIN);
  if (view.wide_toolbar) lv_obj_set_style_border_width(obj, 0, LV_PART_MAIN);
  lv_obj_set_style_shadow_width(obj, 0, LV_PART_MAIN);
  lv_obj_set_style_radius(obj, 8, LV_PART_MAIN);
  control_modal_apply_pressed_fill(obj);
  return obj;
}

inline lv_obj_t *action_button(View &view, Action action, const char *caption, int x, int y, int width, int height) {
  auto *obj = make_button(view, x, y, width, height);
  auto *text = obj ? label(view, obj, width - 8) : nullptr;
  if (!text) return nullptr;
  lv_obj_set_style_text_align(text, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
  lv_label_set_long_mode(text, LV_LABEL_LONG_CLIP);
  lv_label_set_text_static(text, espcontrol_i18n(caption));
  lv_obj_center(text);
  if (action == Action::VIEWS) view.mode_label = text;
  if (action == Action::FILTER) view.filter_label = text;
  if (action == Action::TODAY) view.today_label = text;
  if (action == Action::LATER) view.later_label = text;
  bind_navigation_button_action(obj, on_action, reinterpret_cast<void *>(static_cast<uintptr_t>(action)));
  return obj;
}

inline bool build_widgets(View &view, int width, int height) {
  constexpr int inset = 10, gap = 6, button_height = 46;
  const int content_width = width - 2 * inset;
  const int row_height = std::max(button_height, static_cast<int>(lv_font_get_line_height(view.font)) + 10);
  view.pane_bottom = height - button_height - 2 * inset;
  view.row_height = row_height;
  view.wide_detail = content_width >= 840;
  view.wide_toolbar = width >= 1100 && height >= 650;
  const int nav_width = view.wide_toolbar ? 112 : (content_width - gap * 4) / 5;
  const int profile_top = view.wide_toolbar ? 61 : DEFAULT_PANE_TOP - 2;
  const bool profile_bar = view.wide_detail && view.profiles.count;
  view.pane_top = profile_top + (profile_bar ? PROFILE_BAR_HEIGHT + 4 : 2);
  view.wide_week = view.wide_detail && view.pane_bottom - view.pane_top >= row_height * 6;
  view.schedule_band_rows = view.wide_week ? SCHEDULE_ALL_DAY_ROWS : 1;
  if (view.wide_toolbar) view.schedule_scale = 30;
  view.week_header = view.wide_week ? row_height :
      std::max(row_height, 2 * static_cast<int>(lv_font_get_line_height(view.font)) + 6);
  const int detail_top = std::max(view.pane_top, DEFAULT_PANE_TOP);
  const int available = view.pane_bottom - detail_top;
  view.schedule_days = schedule_day_count(width, content_width, schedule_gutter(view), view.schedule_limit);
  const int filter_width = std::min(146, content_width / 4);
  constexpr int back_width = 96;
  const int controls_right = width - inset - filter_width - gap - (view.write_sources ? filter_width + gap : 0);
  constexpr std::array<int, 4> control_widths{48, 92, 48, 140};
  int control_left = controls_right - 3 * gap;
  for (const int control_width : control_widths) control_left -= control_width;
  view.heading_inset = view.wide_toolbar ? inset + back_width + gap : inset;
  view.heading_width = view.wide_toolbar ? control_left - view.heading_inset - gap : content_width - filter_width - gap;
  view.heading_shortcut = filter_width + gap;
  view.heading = label(view, view.overlay, view.heading_width);
  view.detail = label(view, view.overlay, content_width);
  if (!view.heading || !view.detail) return false;
  lv_obj_set_pos(view.heading, view.heading_inset, view.wide_toolbar ? 13 : 10);
  lv_label_set_long_mode(view.heading, LV_LABEL_LONG_CLIP);
  lv_obj_set_pos(view.detail, inset, view.pane_top);
  lv_obj_set_style_text_align(view.heading, view.wide_toolbar ? LV_TEXT_ALIGN_LEFT : LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
  const int upper = view.wide_toolbar ? 5 : 0;
  view.filter_button = action_button(view, Action::FILTER, "Filter", width - inset - filter_width, upper, filter_width, 44);
  view.tomorrow_button = action_button(view, Action::TOMORROW, "Tomorrow", view.heading_inset, upper, filter_width, 44);
  if (!view.filter_button || !view.tomorrow_button) return false;
  if (view.write_sources) {
    view.write_actions[0] = action_button(view, Action::ADD, "+ Event", width - inset - 2 * filter_width - gap, upper, filter_width, 44);
    view.write_actions[1] = action_button(view, Action::EDIT, "Edit", width - inset - 2 * filter_width - gap, 44, filter_width, 46);
    view.write_actions[2] = action_button(view, Action::DELETE, "Delete", width - inset - filter_width, 44, filter_width, 46);
    if (std::any_of(view.write_actions.begin(), view.write_actions.end(), [](const auto *button) { return !button; }))
      return false;
  }
  lv_obj_set_style_border_color(view.filter_button, lv_color_hex(current_theme().text_primary), LV_PART_MAIN);
  constexpr const char *captions[] = {"Back", "<", "Today", ">"};
  const int toolbar_width = (content_width - gap * 4) / 6;
  for (size_t i = 0; i < 4; ++i) {
    const int left = view.wide_toolbar ? (i ? control_left : inset) : inset + i * (toolbar_width + gap);
    const int control_width = view.wide_toolbar ? (i ? control_widths[i - 1] : back_width) : toolbar_width;
    auto *button = action_button(view, static_cast<Action>(i), captions[i], left,
                                  view.wide_toolbar ? upper : 44, control_width, button_height);
    if (!button) return false;
    if (i) {
      view.toolbar[i - 1] = button;
      control_left += control_width + gap;
    }
  }
  const int view_left = 4 * (toolbar_width + gap);
  view.toolbar.back() = action_button(view, Action::VIEWS, "Day", view.wide_toolbar ? control_left : inset + view_left,
      view.wide_toolbar ? upper : 44, view.wide_toolbar ? control_widths.back() : content_width - view_left, button_height);
  if (!view.toolbar.back()) return false;
  if (profile_bar) {
    view.profile_bar = lv_obj_create(view.overlay);
    if (!view.profile_bar) return false;
    lv_obj_remove_style_all(view.profile_bar);
    lv_obj_set_pos(view.profile_bar, inset, profile_top);
    lv_obj_set_size(view.profile_bar, content_width, PROFILE_BAR_HEIGHT);
    lvgl_flags::set<LV_OBJ_FLAG_SCROLLABLE>(view.profile_bar, false);
    lvgl_flags::set<LV_OBJ_FLAG_CLICKABLE>(view.profile_bar, true);
    if (!lv_obj_add_event_cb(view.profile_bar, draw_profile_bar, LV_EVENT_DRAW_MAIN, &view) ||
        !lv_obj_add_event_cb(view.profile_bar, on_profile_bar, LV_EVENT_PRESSED, &view)) return false;
  }
  view.date_grid = lv_obj_create(view.overlay);
  if (!view.date_grid) return false;
  lv_obj_remove_style_all(view.date_grid);
  lv_obj_set_pos(view.date_grid, inset, view.pane_top);
  lv_obj_set_width(view.date_grid, content_width);
  lvgl_flags::set<LV_OBJ_FLAG_CLICKABLE>(view.date_grid, true);
  lvgl_flags::set<LV_OBJ_FLAG_PRESS_LOCK>(view.date_grid, true);
  lvgl_flags::set<LV_OBJ_FLAG_SCROLLABLE>(view.date_grid, false);
  lvgl_flags::set<LV_OBJ_FLAG_HIDDEN>(view.date_grid, true);
  if (!lv_obj_add_event_cb(view.date_grid, draw_grid, LV_EVENT_DRAW_MAIN, &view) ||
      !lv_obj_add_event_cb(view.date_grid, on_grid, LV_EVENT_PRESSED, &view) ||
      !lv_obj_add_event_cb(view.date_grid, on_grid, LV_EVENT_PRESSING, &view) ||
      !lv_obj_add_event_cb(view.date_grid, on_grid, LV_EVENT_RELEASED, &view)) return false;
  const int bottom = height - button_height - inset;
  const int status_width = content_width - 2 * (nav_width + gap);
  view.read_status = label(view, view.overlay, status_width);
  if (!view.read_status) return false;
  lv_obj_set_pos(view.read_status, inset + nav_width + gap, bottom);
  lv_obj_set_style_text_align(view.read_status, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
  view.earlier = action_button(view, Action::EARLIER, "1 hour", inset, bottom, nav_width, button_height);
  view.later = action_button(view, Action::LATER, "30 min", width - nav_width - inset, bottom, nav_width, button_height);
  if (!view.earlier || !view.later) return false;
  view.detail_panel = lv_obj_create(view.overlay);
  if (!view.detail_panel) return false;
  const int detail_width = view.wide_detail ? content_width / 2 : content_width;
  constexpr int pad = 16;
  control_modal_style_panel(view.detail_panel, 10);
  lv_obj_set_size(view.detail_panel, detail_width, available);
  lv_obj_set_pos(view.detail_panel, width - inset - detail_width, detail_top);
  lv_obj_set_style_pad_all(view.detail_panel, pad, LV_PART_MAIN);
  lv_obj_set_scroll_dir(view.detail_panel, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(view.detail_panel, LV_SCROLLBAR_MODE_AUTO);
  lvgl_flags::set<LV_OBJ_FLAG_SCROLLABLE>(view.detail_panel, true);
  lvgl_flags::set<LV_OBJ_FLAG_HIDDEN>(view.detail_panel, true);
  view.event_text = label(view, view.detail_panel, detail_width - 2 * pad);
  if (!view.event_text) return false;
  return true;
}

inline bool configure_sources(View &view, std::string_view list, char delimiter) {
  const auto previous = view.source_count;
  if (!append_sources(view.sources, view.source_count, list, delimiter)) return false;
  for (uint8_t index = previous; index < view.source_count; ++index) {
    const auto name = view.sources[index];
    auto *storage = view.source_names[index];
    std::memcpy(storage, name.data(), name.size());
    storage[name.size()] = '\0';
    view.sources[index] = {storage, name.size()};
  }
  return true;
}

inline bool initialize(View &view, bool fixture, CompactEventCache::Bank **warm = nullptr) {
  auto *display = lv_disp_get_default();
  if (active() || !display || !view.font) return false;
#ifdef ESPCONTROL_FAMILY_CALENDAR_BENCH
  bench::record(bench::Calendar::OPENING);
  bench::record(bench::Drawing::IDLE);
  view.bench_started = lv_tick_get();
  view.diagnostics = true;
#endif
  view.overlay = lv_obj_create(lv_layer_top());
  if (!view.overlay) return false;
  control_modal_style_overlay(view.overlay);
  lv_obj_set_style_bg_color(view.overlay, lv_color_hex(current_theme().background), LV_PART_MAIN);
  lv_obj_set_style_bg_opa(view.overlay, LV_OPA_COVER, LV_PART_MAIN);
  lvgl_flags::set<LV_OBJ_FLAG_CLICKABLE>(view.overlay, true);
  if (!build_widgets(view, lv_disp_get_hor_res(display), lv_disp_get_ver_res(display))) return false;
  if (view.automatic_view && view.wide_week) view.mode = view.wide_toolbar ? CalendarView::SCHEDULE : CalendarView::WEEK;
  if (view.mode == CalendarView::SCHEDULE) center_schedule(view);
  if (view.source_count) {
    const bool reuse = warm && *warm;
    auto *published = reuse ? *warm : allocate<CompactEventCache::Bank>();
    if (!published) return false;
    view.cache.emplace(*published);
    if (reuse) *warm = nullptr;
  } else if (fixture) {
    view.fixture = allocate<CompactSnapshot>();
    if (!view.fixture) return false;
    populate_fixture(view);
  }
  active() = &view;
#ifdef ESPCONTROL_FAMILY_CALENDAR_BENCH
  view.bench_display = display;
  lv_display_add_event_cb(display, bench_refresh_complete, LV_EVENT_REFR_READY, &view);
  bench::record(bench::Calendar::OPEN);
  log_memory("open");
#endif
  show_range(view);
  return true;
}

inline void open(Date today, const lv_font_t *font, bool use_12h, const char *sources) {
  auto *core = active_espcontrol_app_core();
  if (active() || !core || screen_lock_enabled() ||
      control_modal_active().kind != ControlModalKind::NONE ||
      !core->display().current_mode_is(DisplayMode::ACTIVE)) return;
  log_memory("before open");
  auto *storage = allocate<View>();
  if (!storage) return;
  auto &view = *storage;
  if (!configure_sources(view, sources, ',')) {
    ESP_LOGW("family_calendar", "Expected up to eight distinct calendar entity IDs");
    return release(storage);
  }
  view.today = view.date = today;
  view.font = font;
  view.use_12h = use_12h;
  view.diagnostics = true;
  if (!initialize(view, true)) {
    destroy(storage);
    return;
  }
  control_modal_set_active(ControlModalKind::FAMILY_CALENDAR, view.overlay, close,
                           ControlModalDismissPolicy::DISMISS);
  log_memory("open");
}

}  // namespace espcontrol::family_calendar::ui

#include "family_calendar_editor.h"
