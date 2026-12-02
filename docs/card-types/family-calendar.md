---
title: Family Calendar
description: Browse events from your Home Assistant calendars on an EspControl touchscreen.
---

# Family Calendar

Add a **Family Calendar** card to open a full-screen calendar from your dashboard. You can combine up to eight Home Assistant calendars, browse a daily or multi-day timeline, see a month at a glance, and tap events for details.

## Set up the card

1. Set up a calendar in Home Assistant, such as a Local Calendar or a calendar connected through Google Calendar or CalDAV.
2. In the ESPHome integration in Home Assistant, open the panel’s configuration and enable **Allow the device to perform Home Assistant actions**. The panel uses this permission to request events.
3. In the EspControl configurator, add a **Family Calendar** card to Home or a subpage. Select your first calendar, then add any additional calendars. Set the starting view to Day, Multi Day, Month, or Automatic.
4. Apply the dashboard changes and tap the card on your panel.

For a card at least two columns wide, turn on **Show next event on wide cards** under **Card Settings**. While that dashboard page is visible, the card can show the next event from its selected calendars for today or tomorrow. An all-day event already in progress can appear here. The preview is off by default.

## Organise calendars by profile

In the configurator, open **Family profiles** to add up to eight names and colours. Assign each calendar to one or more of those profiles. The panel shows events from all configured calendars, including unassigned events. Calendars start in read-only mode.

Profile colours help identify events. An event assigned to several profiles appears once.

## Browse events

Tap the layout icon to cycle through **Day → Multi Day → Month → Day**. The selected date stays the same. Press and hold the icon to refresh the current view. Automatic opens Multi Day on roomy landscape displays and Day on compact panels. Cards previously set to Week open Multi Day.

Day shows one date on a timeline. Multi Day uses the same timeline with five columns by default on the 10-inch landscape panel. Set **Maximum days in Multi Day** in Card Settings to change how many dates fit. The arrows move by the number of dates shown. Swipe left across the calendar to move forward, or right to move back, just like the arrows. Tap the calendar icon between the arrows to put today first and recentre the timeline. From Day, the right arrow opens the next date.

Swipe up or down to browse the hours. The grid lines and labels mark whole hours. Each timed card spans its event’s start and end times, with a small gap inside the grid lines. Titles sit on the left, centred vertically, and wrap onto as many full lines as the card can show. Up to three overlapping events appear side by side.

The day headings and all-day events stay pinned above the hours. A multi-day all-day event appears as one card across the dates it covers. Each all-day row grows to fit the title that needs the most lines. Shorter titles stay vertically centred. If the band fills the available space, swipe up or down inside it to read the rest.

If you set a custom card background, past and upcoming events use that colour. Events happening now use the card’s **Active state colour**. Overlapping events each light up, and all-day events stay lit through their last day. Select **Global** to use the system on colour or **Custom** to pick a colour for this calendar.

Tap an event for details. Tap a date heading in Multi Day to open its Day timeline, then tap the Day heading for a scrollable list of that date’s events. A crowded or very short event can also open the list. If the list shows **More**, tap it to browse additional pages. Use the arrows to change pages, **Source** to switch calendars, or **Retry** if the calendar changed. The back chevron returns to the previous screen.

Month highlights today’s whole tile in the calendar card’s active colour. On wider displays, event names appear beneath the date when space allows. They use the same small, softer text as dashboard card sublabels and keep their event colours. Tap a date to open its Day timeline. Month starts each week on Monday by default. Under **Card Settings**, choose Sunday to make it the first column.

## Check event details

Tap an event to see its local dates and times, assigned profiles, and source calendar. A question mark marks an event that the source reports as tentative. The panel can load a short location and notes preview when it finds a unique match in Home Assistant. The details stay open during a calendar refresh. Tap the back chevron to return to the same spot in the calendar.

If Home Assistant goes offline, the panel can show the last loaded range and its refresh time, including after you close and reopen the same card. A date outside that range shows that it hasn't loaded. The panel keeps one calendar range in memory and clears it when the dashboard configuration changes or the device needs the memory.

If the panel reports a timeout while Home Assistant is connected, check **Allow the device to perform Home Assistant actions** in the ESPHome integration, then press and hold the layout icon to retry.

## Create and edit Local Calendar events

On supported firmware, you can enable on-panel editing for Home Assistant Local Calendar. The optional [EspControl Calendar integration](https://github.com/jtenniswood/espcontrol/tree/main/common/homeassistant/custom_components/espcontrol_calendar) must be installed in Home Assistant. Copy the integration folder to `custom_components/espcontrol_calendar` next to `configuration.yaml`, add the Local Calendar entity IDs you want to allow, then restart Home Assistant.

```yaml
espcontrol_calendar:
  writable_calendars:
    - calendar.family
```

In the configurator, open **Family profiles** and turn on **Allow editing on this panel** for each Local Calendar you want this card to edit. On the panel, tap **+ Event** to create an event. Choose the calendar, enter a title and set the dates using `YYYY-MM-DD`. For an all-day event, the end date is the last day you want included. For a timed event, enter the start and end as 24-hour times, such as `14:30`. Location, notes and repeat are optional.

With version 0.2.0 or later of the EspControl Calendar integration, you can change who an individual event belongs to. In **Add event** or **Edit event**, turn off **Use default profiles** and select the people you want. Leave every name clear to mark the event as **Unassigned**. Turn **Use default profiles** back on to inherit the calendar’s profiles, or the series’ profiles for an individual occurrence. A profile selection made when creating a repeating event applies to the whole series.

Home Assistant stores these overrides separately from the event details. To see the same assignments on another panel, configure the same profile names and enable **Allow editing on this panel** for that Local Calendar there too.

Open an eligible event for **Edit** or **Delete**. For a repeating event, the action applies to the selected occurrence. If the panel shows **Check calendar to confirm** after saving, check whether the change is present before trying again. Google Calendar, CalDAV and subscribed calendars can be read through Home Assistant. Make changes to those calendars in Home Assistant or the calendar provider's app.
