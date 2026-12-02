#pragma once

#include "page_modal_runtime.h"

namespace espcontrol::pages {

struct PageFamilyCalendarStyle {
  void *owner{nullptr};
  const lv_font_t *(*font)(void *, PageModalToken){nullptr};
};

class PageFamilyCalendarModal final : public PageModalPort {
 public:
  using OriginValid = bool (*)(void *, PageBindingToken);
  PageFamilyCalendarModal(PageFamilyCalendarStyle style, void *owner, OriginValid valid)
      : style_(style), owner_(owner), valid_(valid) {}
  void install(PageModalRuntime &runtime) { runtime_ = &runtime; }

  bool valid_origin(PageBindingToken token) const override {
    return valid_ && valid_(owner_, token);
  }

  ControlModalKind kind(const PageStore &store, ConfigurationHandle card) const override {
    const auto *row = store.card(card);
    return runtime_ && row && store.field(*row, CardField::TYPE) == "family_calendar"
        ? ControlModalKind::FAMILY_CALENDAR : ControlModalKind::NONE;
  }

  bool ready() const override { return lv_is_initialized(); }
  // The calendar can stay on screen while Home Assistant is offline.
  bool connected() const override { return true; }
  uint32_t connection_generation() const override { return 0; }

  void *create(const PageStore &store, ConfigurationHandle card, PageModalToken token) override {
    if (view_ || family_calendar::ui::active() || kind(store, card) != token.kind || !style_.font ||
        !ha_internal_heap_available("family calendar")) return nullptr;
    const auto *font = style_.font(style_.owner, token);
    if (!font) return nullptr;
    const auto *row = store.card(card);
    const std::string options(store.field(*row, CardField::OPTIONS));
    auto *view = family_calendar::ui::allocate<family_calendar::ui::View>();
    if (!view) return nullptr;
    const auto main_calendar = store.field(*row, CardField::ENTITY);
    const auto more = cfg_option_value(options, "calendar_sources");
    if (!family_calendar::ui::configure_sources(*view, main_calendar, '|') ||
        (!main_calendar.empty() && !family_calendar::ui::configure_sources(*view, more, '|'))) {
      view->source_count = 0;
    }
    const auto start_view = cfg_option_value(options, "calendar_view");
    if (start_view == "week") view->mode = family_calendar::CalendarView::WEEK;
    if (start_view == "month") view->mode = family_calendar::CalendarView::MONTH;
    if (start_view == "schedule") view->mode = family_calendar::CalendarView::SCHEDULE;
    view->automatic_view = start_view.empty();
    view->monday = cfg_option_value(options, "calendar_week_start") != "sunday";
    const auto schedule_days = cfg_option_value(options, "calendar_schedule_days");
    if (schedule_days.size() == 1 && schedule_days[0] >= '1' && schedule_days[0] <= '7')
      view->schedule_limit = schedule_days[0] - '0';
    view->profiles.load(cfg_option_value(options, "calendar_profiles"),
                        cfg_option_value(options, "calendar_source_profiles"));
    view->font = font;
    view->use_12h = calendar_date_state().use_12h;
    view->owner = this;
    view->input_allowed = [](void *owner) {
      const auto &modal = *static_cast<PageFamilyCalendarModal *>(owner);
      return modal.runtime_->interactive(modal.token_);
    };
    view->request_close = [](void *owner) {
      const auto &modal = *static_cast<PageFamilyCalendarModal *>(owner);
      modal.runtime_->notify_closed(modal.token_);
    };
    view->time_valid = local_today(view->today);
    view->date = view->today;
    view_ = view;
    token_ = token;
    return view;
  }

  bool initialize(void *context, PageModalToken token) override {
    if (context != view_ || token.opening != token_.opening) return false;
    last_check_ = lv_tick_get();
    connection_ = ha_read_coordinator().connection_generation();
    return family_calendar::ui::initialize(*view_, false);
  }
  bool visible(void *context) const override {
    return context == view_ && view_ && view_->overlay &&
        !lvgl_flags::is_set<LV_OBJ_FLAG_HIDDEN>(view_->overlay);
  }
  void update(void *context, PageModalToken token) override {
    if (context != view_ || token.opening != token_.opening) return;
    const uint32_t tick = lv_tick_get();
    if (tick - last_check_ < 1000) return;
    last_check_ = tick;
    family_calendar::Date today;
    if (!local_today(today)) return;
    const auto connection = ha_read_coordinator().connection_generation();
    const bool day_changed = today.day != view_->today.day;
    const bool refresh_due = view_->cache && !view_->slices_remaining && tick - view_->last_read >= 120000;
    if (!view_->time_valid || day_changed || connection != connection_ || refresh_due) {
      const bool move_to_today = !view_->time_valid || (day_changed && view_->date.day == view_->today.day);
      if (move_to_today) {
        view_->date = today;
        view_->selected = family_calendar::ui::NO_EVENT;
        view_->offset = 0;
      }
      view_->time_valid = true;
      view_->today = today;
      connection_ = connection;
      if (move_to_today && view_->mode == family_calendar::CalendarView::SCHEDULE)
        family_calendar::ui::center_schedule(*view_);
      family_calendar::ui::show_range(*view_);
    }
    if (view_->mode == family_calendar::CalendarView::SCHEDULE)
      family_calendar::ui::update_schedule_clock(*view_, family_calendar::local_minute(std::time(nullptr)));
  }
  ControlModalDismissPolicy dismiss_policy(void *) const override { return ControlModalDismissPolicy::DISMISS; }
  void retire(void *, PageModalClose) override { family_calendar::ui::retire(*view_); }
  void destroy(void *) override {
    family_calendar::ui::destroy(view_);
    view_ = nullptr;
    token_ = {};
  }

 private:
  static bool local_today(family_calendar::Date &result) {
    const time_t now = std::time(nullptr);
    std::tm local{};
    if (!localtime_r(&now, &local) || local.tm_year < 119) return false;
    result = family_calendar::civil_date(local.tm_year + 1900, local.tm_mon + 1, local.tm_mday);
    return true;
  }

  PageFamilyCalendarStyle style_;
  void *owner_;
  OriginValid valid_;
  PageModalRuntime *runtime_{nullptr};
  family_calendar::ui::View *view_{nullptr};
  PageModalToken token_{};
  uint32_t last_check_{0}, connection_{0};
};

}  // namespace espcontrol::pages
