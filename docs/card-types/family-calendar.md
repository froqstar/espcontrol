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

In the configurator, open **Family profiles** to add up to eight names and colours. Assign each calendar to one or more of those profiles. Any calendar left unassigned is available under **Unassigned** on the panel. The configurator shows the current read-only access for each source.

On the panel, tap **Filter**, choose whose events to show, then tap **Done**. Shared events appear once when any of their profiles is selected. Tap **Show all** to restore every profile, or choose **Refresh** to request the current range from Home Assistant.

## Browse events

Use **Today** to return to the current date. The arrows move by one day, week, or month, depending on the view. Automatic opens Day on compact panels and Week on wider panels.

Tap the name of the current view to pick **Day**, **Week**, **Month**, or **Schedule**. Switching views keeps the selected date. In today's Day view, tap **Tomorrow** to go straight to the next day's agenda.

Swipe up or down in the Day agenda to browse events. All-day events appear above timed events. An arrow before a time means the event started on an earlier date.

Weeks start on Monday by default. Under **Card Settings**, choose Sunday to make it the first column in Week and Month.

On a wide display, the Week grid uses a shared row for multi-day all-day events. Tap a span or an event for details, or tap a day heading or overflow count to open that day's full agenda. On a compact display, tap a date in the seven-day selector to switch agendas. Tap **Back** to leave event details or return to the dashboard.

In Month view, tap any date to open its Day agenda, then use **Back** to return to the grid. Compact displays show an event count or dot. Wider displays can show event titles and an overflow count when there is room and all data for that date has loaded.

In Schedule, swipe up or down the time grid to browse hours. Switch between one-hour and half-hour lines to change the scale. The arrows move by the number of days on screen, and **Today** brings the current time into view. Tap a day heading or a crowded column marker to see the Day agenda. Use **Maximum days in Schedule** to show fewer columns on wider screens. Compact screens show one day.

## Check event details

Tap an event to see its local dates and times, assigned profiles, and source calendar. A question mark marks an event that the source reports as tentative. The panel can load a short location and notes preview when it finds a unique match in Home Assistant. The details stay open during a calendar refresh. Tap **Back** to return to the same spot in the calendar.

If Home Assistant goes offline, the panel can show the last loaded range and its refresh time, including after you close and reopen the same card. A date outside that range shows that it hasn't loaded. The panel keeps one calendar range in memory and clears it when the dashboard configuration changes or the device needs the memory. Add or change events in Home Assistant or the calendar provider's app.
