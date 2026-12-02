---
title: Family Calendar
description: Browse events from your Home Assistant calendars on an EspControl touchscreen.
---

# Family Calendar

Add a **Family Calendar** card to open a full-screen calendar from your dashboard. You can combine up to eight Home Assistant calendars, browse by day, week, or month, see timed events in Schedule, and tap events for details.

## Set up the card

1. Set up a calendar in Home Assistant, such as a Local Calendar or a calendar connected through Google Calendar or CalDAV.
2. In the ESPHome integration in Home Assistant, open the panel’s configuration and enable **Allow the device to perform Home Assistant actions**. The panel uses this permission to request events.
3. In the EspControl configurator, add a **Family Calendar** card to Home or a subpage. Select your first calendar, then add any additional calendars. Set the starting view to Day, Week, Month, Schedule, or Automatic.
4. Apply the dashboard changes and tap the card on your panel.

For a card at least two columns wide, turn on **Show next event on wide cards** under **Card Settings**. While that dashboard page is visible, the card can show the next event from its selected calendars for today or tomorrow. An all-day event already in progress can appear here. The preview is off by default.

## Organise calendars by profile

In the configurator, open **Family profiles** to add up to eight names and colours. Assign each calendar to one or more of those profiles. Any calendar left unassigned is available under **Unassigned** on the panel. Calendars start in read-only mode.

On the panel, tap **Filter**, choose whose events to show, then tap **Done**. Shared events appear once when any of their profiles is selected. Tap **Show all** to restore every profile, or choose **Refresh** to request the current range from Home Assistant.

## Browse events

Use **Today** to return to the current date. The arrows move by one day, week, or month, depending on the view. Automatic opens Schedule on a 10-inch landscape panel, Week on mid-sized landscape panels, and Day on compact panels.

Tap the name of the current view to pick **Day**, **Week**, **Month**, or **Schedule**. Switching views keeps the selected date. In today's Day view, tap **Tomorrow** to go straight to the next day's agenda.

Swipe up or down in the Day agenda to browse events. All-day events appear above timed events. An arrow before a time means the event started on an earlier date.

If a busy day shows **More**, tap it to browse the calendar in pages. Use the arrows to move between pages and **Source** to switch between calendars with additional events. If events change while you are paging, use **Retry** to start with the updated list.

Weeks start on Monday by default. Under **Card Settings**, choose Sunday to make it the first column in Week and Month.

On a wide display, the Week grid uses a shared row for multi-day all-day events. Tap a span or an event for details, or tap a day heading or overflow count to open that day's full agenda. On a compact display, tap a date in the seven-day selector to switch agendas. Tap **Back** to leave event details or return to the dashboard.

In Month view, tap any date to open its Day agenda, then use **Back** to return to the grid. Compact displays show an event count or dot. Wider displays can show event titles and an overflow count when there is room and all data for that date has loaded.

In Schedule, swipe up or down to browse the hours. The day headings and all-day band stay pinned. Multi-day all-day events span the dates they cover. Timed events that overlap appear side by side in up to three lanes. Tap an event for details, or tap the day heading to reach the full agenda when the grid is crowded or an event is too short to tap comfortably. Family filter chips are visible on wide screens when profiles are configured.

Switch between one-hour and half-hour lines to change the scale. The arrows move by the number of days on screen, and **Today** brings the current time into view. A 10-inch landscape screen shows five days by default. Use **Maximum days in Schedule** to fit up to seven days where space allows. Compact screens show one day.

## Check event details

Tap an event to see its local dates and times, assigned profiles, and source calendar. A question mark marks an event that the source reports as tentative. The panel can load a short location and notes preview when it finds a unique match in Home Assistant. The details stay open during a calendar refresh. Tap **Back** to return to the same spot in the calendar.

If Home Assistant goes offline, the panel can show the last loaded range and its refresh time, including after you close and reopen the same card. A date outside that range shows that it hasn't loaded. The panel keeps one calendar range in memory and clears it when the dashboard configuration changes or the device needs the memory.

If the panel reports a timeout while Home Assistant is connected, check **Allow the device to perform Home Assistant actions** in the ESPHome integration, then use **Refresh** in the calendar’s Filter menu.

## Create and edit Local Calendar events

On supported firmware, you can enable on-panel editing for Home Assistant Local Calendar. The optional [EspControl Calendar integration](https://github.com/jtenniswood/espcontrol/tree/main/common/homeassistant/custom_components/espcontrol_calendar) must be installed in Home Assistant. Copy the integration folder to `custom_components/espcontrol_calendar` next to `configuration.yaml`, add the Local Calendar entity IDs you want to allow, then restart Home Assistant.

```yaml
espcontrol_calendar:
  writable_calendars:
    - calendar.family
```

In the configurator, open **Family profiles** and turn on **Allow editing on this panel** for each Local Calendar you want this card to edit. On the panel, tap **+ Event** to create an event. Choose the calendar, enter a title and set the dates using `YYYY-MM-DD`. For an all-day event, the end date is the last day you want included. For a timed event, enter the start and end as 24-hour times, such as `14:30`. Location, notes and repeat are optional.

With version 0.2.0 or later of the EspControl Calendar integration, you can change who an individual event belongs to. In **Add event** or **Edit event**, turn off **Use default profiles** and select the people you want. Leave every name clear to show it under **Unassigned**. Turn **Use default profiles** back on to inherit the calendar’s profiles, or the series’ profiles for an individual occurrence. A profile selection made when creating a repeating event applies to the whole series.

Home Assistant stores these overrides separately from the event details. To see the same assignments on another panel, configure the same profile names and enable **Allow editing on this panel** for that Local Calendar there too.

Open an eligible event for **Edit** or **Delete**. For a repeating event, the action applies to the selected occurrence. If the panel shows **Check calendar to confirm** after saving, check whether the change is present before trying again. Google Calendar, CalDAV and subscribed calendars can be read through Home Assistant. Make changes to those calendars in Home Assistant or the calendar provider's app.
