#pragma once

// The optional hardware preview shares the dashboard's modal lifecycle.
#include <new>

#include "family_calendar_response.h"

namespace espcontrol::family_calendar::preview {

constexpr size_t MAX_ROWS = 10, NO_EVENT = SIZE_MAX;
enum class Action : uint8_t { BACK, PREVIOUS, TODAY, NEXT, EARLIER, LATER };
enum class ReadState { READY, LOADING, PARTIAL, UNAVAILABLE };

struct Row {
  lv_obj_t *button{nullptr}, *label{nullptr};
  size_t index{NO_EVENT};
  char text[MAX_TITLE_BYTES + 36]{};
};

struct View {
  CompactSnapshot *events{nullptr};
  Date today, date, loaded_date;
  const lv_font_t *font{nullptr};
  const char *entity{nullptr};
  lv_obj_t *overlay{nullptr}, *heading{nullptr}, *detail{nullptr};
  lv_obj_t *earlier{nullptr}, *later{nullptr}, *read_status{nullptr};
  lv_timer_t *timeout{nullptr};
  uint32_t request{0};
  size_t rows_visible{0}, offset{0}, selected{NO_EVENT};
  bool use_12h{false};
  ReadState read_state{ReadState::READY};
  char heading_text[64]{}, detail_text[MAX_TITLE_BYTES + 48]{};
  Row rows[MAX_ROWS];
};

inline View *&active() {
  static View *view = nullptr;
  return view;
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

inline uint32_t clear_request(View &view) {
  const uint32_t call = view.request;
  view.request = 0;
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

inline void close() {
  auto *view = active();
  if (!view) return;
  active() = nullptr;
  cancel_request(*view);
  control_modal_delete_overlay(ControlModalKind::FAMILY_CALENDAR, view->overlay);
  release(view->events);
  release(view);
  log_memory("closed");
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
  Event event;
  event.interval = {view.today.day, view.today.day + 2};
  event.all_day = true;
  view.events->append(event, "Family visit");
  event.all_day = false;
  constexpr const char *titles[] = {"Swim practice", "School pickup", "Food shop"};
  for (int day = -1; day <= 1; ++day) {
    const auto range = local_day({view.today.day + day}).instants;
    for (int index = 0; index < (day == 0 ? 24 : 3); ++index) {
      const auto start = range.start + 8 * 3600 + index * 1800;
      event.interval = {start, start + (index % 2 == 0 ? 1800 : 3600)};
      view.events->append(event, titles[index % 3]);
    }
  }
  view.events->sort();
}

inline void render(View &view) {
  const auto date = civil_fields(view.date);
  std::snprintf(view.heading_text, sizeof(view.heading_text), "%d %s %d", date.day,
                calendar_month_name(date.month), date.year);
  lv_label_set_text_static(view.heading, view.heading_text);
  const bool detail_open = view.selected != NO_EVENT;
  const bool has_day = view.events && (!view.entity[0] || view.loaded_date.day == view.date.day);
  size_t rows = 0;
  const auto remaining = !has_day ? 0 : view.events->day_rows(local_day(view.date), {}, view.offset,
      detail_open ? 0 : view.rows_visible, [&](size_t index, const Event &event, const char *title) {
        auto &row = view.rows[rows++];
        row.index = index;
        char time[32];
        if (event.all_day) std::snprintf(time, sizeof(time), "%s", espcontrol_i18n("All day"));
        else format_time(time, sizeof(time), event.interval.start, view.use_12h);
        std::snprintf(row.text, sizeof(row.text), "%s   %s", time, title);
        lv_label_set_text_static(row.label, row.text);
        lvgl_flags::set<LV_OBJ_FLAG_HIDDEN>(row.button, false);
      });
  for (size_t index = rows; index < view.rows_visible; ++index) {
    view.rows[index].index = NO_EVENT;
    lvgl_flags::set<LV_OBJ_FLAG_HIDDEN>(view.rows[index].button, true);
  }
  lvgl_flags::set<LV_OBJ_FLAG_HIDDEN>(view.earlier, detail_open || view.offset == 0);
  lvgl_flags::set<LV_OBJ_FLAG_HIDDEN>(view.later, detail_open || remaining <= view.rows_visible);
  const char *status = "";
  switch (view.read_state) {
    case ReadState::READY: break;
    case ReadState::LOADING: status = espcontrol_i18n("Loading"); break;
    case ReadState::PARTIAL: status = espcontrol_i18n("Partial calendar data"); break;
    case ReadState::UNAVAILABLE: status = espcontrol_i18n("Calendar unavailable"); break;
  }
  lv_label_set_text_static(view.read_status, status);
  if (!detail_open) {
    const bool complete = view.read_state == ReadState::READY;
    lv_label_set_text_static(view.detail, complete && remaining == 0 ? espcontrol_i18n("No events") : "");
    return;
  }
  const auto &event = view.events->event(view.selected);
  const char *title = view.events->title(event);
  if (event.all_day) {
    std::snprintf(view.detail_text, sizeof(view.detail_text), "%s\n%s", title, espcontrol_i18n("All day"));
  } else {
    char start[16], end[16];
    format_time(start, sizeof(start), event.interval.start, view.use_12h);
    format_time(end, sizeof(end), event.interval.end, view.use_12h);
    std::snprintf(view.detail_text, sizeof(view.detail_text), "%s\n%s – %s", title, start, end);
  }
  lv_label_set_text_static(view.detail, view.detail_text);
}

inline bool format_utc(int64_t seconds, char (&text)[24]) {
  const auto timestamp = static_cast<time_t>(seconds);
  std::tm utc{};
  return seconds == timestamp && gmtime_r(&timestamp, &utc) &&
      std::strftime(text, sizeof(text), "%Y-%m-%dT%H:%M:%SZ", &utc);
}

inline void accept(uint32_t call, uint32_t connection, const esphome::api::ActionResponse &response) {
  auto *view = active();
  if (!view || view->request != call) return;
  clear_request(*view);
  view->read_state = ReadState::UNAVAILABLE;
  if (response.is_success() && ha_api_state_connected() &&
      connection == ha_read_coordinator().connection_generation()) {
    const auto json = response.get_json();
    const auto *payload = json["response"].as<const char *>();
    const auto size = payload ? strnlen(payload, MAX_RESPONSE_BYTES + 1) : 0;
    if (size && size <= MAX_RESPONSE_BYTES) {
      if (auto *candidate = allocate<CompactSnapshot>()) {
        const auto coverage = decode_response({payload, size}, 0, 0, *candidate);
        log_memory("response decoded");
        if (coverage != Coverage::MALFORMED) {
          candidate->sort();
          release(view->events);
          view->events = candidate;
          candidate = nullptr;
          view->loaded_date = view->date;
          view->offset = 0;
          view->selected = NO_EVENT;
          view->read_state = coverage == Coverage::COMPLETE ? ReadState::READY : ReadState::PARTIAL;
        }
        release(candidate);
      }
    }
  }
  render(*view);
  log_memory("action settled");
}

inline bool send_read(View &view) {
  if (!ha_api_state_connected() || !ha_internal_heap_available("calendar preview request")) return false;
  const auto interval = local_day(view.date).instants;
  char start[24], end[24];
  if (!interval.valid() || !format_utc(interval.start, start) || !format_utc(interval.end, end)) return false;
  // The other dashboard actions use low call-id ranges.
  static uint32_t sequence = 0;
  const uint32_t call = 0x43000000u | (++sequence & 0x00ffffffu);
  esphome::api::HomeassistantActionRequest request;
  if (!ha_action_begin(request, "calendar.get_events", false, 3, call)) return false;
  request.wants_response = true;
  ha_set_action_string(request.response_template, RESPONSE_TEMPLATE);
  ha_action_add_data(request, "entity_id", view.entity);
  ha_action_add_data(request, "start_date_time", start);
  ha_action_add_data(request, "end_date_time", end);
  const auto connection = ha_read_coordinator().connection_generation();
  view.timeout = lv_timer_create([](lv_timer_t *) {
    auto *current = active();
    if (!current) return;
    cancel_request(*current);
    current->read_state = ReadState::UNAVAILABLE;
    render(*current);
  }, 12000, nullptr);
  if (!view.timeout) return false;
  view.request = call;
  if (!ha_register_action_response_callback(call, [call, connection](const esphome::api::ActionResponse &response) {
        accept(call, connection, response);
      }) || !ha_action_send(request)) {
    cancel_request(view);
    return false;
  }
  return true;
}

inline void show_day(View &view) {
  if (view.entity[0]) {
    cancel_request(view);
    view.read_state = ReadState::LOADING;
    if (!send_read(view)) view.read_state = ReadState::UNAVAILABLE;
  }
  render(view);
}

inline void on_action(lv_event_t *event) {
  auto *view = active();
  if (!view) return;
  const auto action = static_cast<Action>(reinterpret_cast<uintptr_t>(lv_event_get_user_data(event)));
  if (action == Action::BACK && view->selected == NO_EVENT) return close();
  view->selected = NO_EVENT;
  switch (action) {
    case Action::BACK: break;
    case Action::PREVIOUS: --view->date.day; view->offset = 0; break;
    case Action::TODAY: view->date = view->today; view->offset = 0; break;
    case Action::NEXT: ++view->date.day; view->offset = 0; break;
    case Action::EARLIER: view->offset -= std::min(view->offset, view->rows_visible); break;
    case Action::LATER: view->offset += view->rows_visible; break;
  }
  if (action == Action::PREVIOUS || action == Action::NEXT || action == Action::TODAY) show_day(*view);
  else render(*view);
}

inline void on_row(lv_event_t *event) {
  auto *view = active();
  const auto *row = static_cast<Row *>(lv_event_get_user_data(event));
  if (!view || !row || row->index == NO_EVENT) return;
  view->selected = row->index;
  render(*view);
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
  lv_obj_set_style_bg_color(obj, lv_color_hex(current_theme().surface_primary), LV_PART_MAIN);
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
  bind_navigation_button_action(obj, on_action, reinterpret_cast<void *>(static_cast<uintptr_t>(action)));
  return obj;
}

inline bool build_widgets(View &view, int width, int height) {
  constexpr int inset = 10, gap = 6, first_row = 100, button_height = 46;
  const int content_width = width - 2 * inset;
  const int nav_width = (content_width - gap * 3) / 4;
  const int row_height = std::max(button_height, static_cast<int>(lv_font_get_line_height(view.font)) + 10);
  const int available = height - first_row - button_height - 2 * inset;
  view.rows_visible = std::clamp(available / (row_height + gap), 1, static_cast<int>(MAX_ROWS));
  view.heading = label(view, view.overlay, content_width);
  view.detail = label(view, view.overlay, content_width);
  if (!view.heading || !view.detail) return false;
  lv_obj_set_pos(view.heading, inset, 10);
  lv_obj_set_pos(view.detail, inset, first_row);
  lv_obj_set_style_text_align(view.heading, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
  constexpr const char *captions[] = {"Back", "‹", "Today", "›"};
  for (size_t i = 0; i < 4; ++i) {
    if (!action_button(view, static_cast<Action>(i), captions[i], inset + i * (nav_width + gap),
                       44, nav_width, button_height)) return false;
  }
  const int bottom = height - button_height - inset;
  const int status_width = content_width - 2 * (nav_width + gap);
  view.read_status = label(view, view.overlay, status_width);
  if (!view.read_status) return false;
  lv_obj_set_pos(view.read_status, inset + nav_width + gap, bottom);
  lv_obj_set_style_text_align(view.read_status, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
  view.earlier = action_button(view, Action::EARLIER, "Previous", inset, bottom, nav_width, button_height);
  view.later = action_button(view, Action::LATER, "Next", width - nav_width - inset, bottom, nav_width, button_height);
  if (!view.earlier || !view.later) return false;
  for (size_t i = 0; i < view.rows_visible; ++i) {
    auto &row = view.rows[i];
    row.button = make_button(view, inset, first_row + i * (row_height + gap), content_width, row_height);
    row.label = row.button ? label(view, row.button, content_width - 20) : nullptr;
    if (!row.label) return false;
    lv_label_set_long_mode(row.label, LV_LABEL_LONG_CLIP);
    lv_obj_align(row.label, LV_ALIGN_LEFT_MID, 10, 0);
    bind_navigation_button_action(row.button, on_row, &row);
  }
  return true;
}

inline void open(Date today, const lv_font_t *font, bool use_12h, const char *entity) {
  auto *core = active_espcontrol_app_core();
  auto *display = lv_disp_get_default();
  if (active() || !core || !display || !font || screen_lock_enabled() ||
      !core->display().current_mode_is(DisplayMode::ACTIVE)) return;
  const std::string_view name(entity);
  if (!name.empty() && (name.substr(0, 9) != "calendar." || name.size() <= 9 ||
      name.size() > 96 || name.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_", 9) != name.npos)) return;
  control_modal_close_active();
  if (control_modal_active().kind != ControlModalKind::NONE) return;
  log_memory("before open");
  auto *storage = allocate<View>();
  if (!storage) return;
  auto &view = *storage;
  active() = &view;
  view.today = view.date = today;
  view.font = font;
  view.entity = entity;
  view.use_12h = use_12h;
  view.overlay = lv_obj_create(lv_layer_top());
  if (!view.overlay) return close();
  control_modal_style_overlay(view.overlay);
  lv_obj_set_style_bg_color(view.overlay, lv_color_hex(current_theme().background), LV_PART_MAIN);
  lv_obj_set_style_bg_opa(view.overlay, LV_OPA_COVER, LV_PART_MAIN);
  lvgl_flags::set<LV_OBJ_FLAG_CLICKABLE>(view.overlay, true);
  if (!build_widgets(view, lv_disp_get_hor_res(display), lv_disp_get_ver_res(display))) return close();
  control_modal_set_active(ControlModalKind::FAMILY_CALENDAR, view.overlay, close,
                           ControlModalDismissPolicy::DISMISS);
  if (!entity[0]) {
    view.events = allocate<CompactSnapshot>();
    if (!view.events) return close();
    populate_fixture(view);
  }
  show_day(view);
  log_memory("open");
}

}  // namespace espcontrol::family_calendar::preview
