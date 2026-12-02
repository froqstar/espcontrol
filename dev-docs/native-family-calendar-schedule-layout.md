# Native Family Calendar schedule layout

The 10-inch landscape panel opens **Schedule** when a card uses the **Automatic** start view. Start with five days on the 1280 × 800 display. Its default 30-minute scale keeps several hours visible while giving event labels room. Saved Day, Week, Month, Schedule, and maximum-day choices still apply. Compact screens open **Day** automatically and display fewer columns in Schedule.

```text
‹ Dashboard     2–6 December 2026           ‹  Today  ›   Schedule   Filter   + Event
  Show all       ● Alex       ● Sam       ● School       Unassigned
                Wed 2        Thu 3        Fri 4          Sat 5          Sun 6
All day         ┌──────────── Family away ────────────┐  ┌ Concert ┐
                ┌ School ┐                +2 more
────────────────────────────────────────────────────────────────────────────────────
09:00           ┌ Swim ┐ ┌ Club ┐
                │09:00 │ │09:00│         ┌ Breakfast ┐
09:30           │      │ └─────┘         │09:30–10:15│
                │      │ ┌ Lesson ┐      └───────────┘
10:00           └──────┘ │09:45   │
                         └────────┘
```

The date range and navigation sit above a slim row of labelled family filters. A light grid separates the days and times. Rounded event blocks borrow their colour from the configured profile and adapt to EspControl’s light or dark theme. Shared events show a few profile markers within one block. **+ Event** appears for an editable calendar.

## Timed overlaps

- Place a card at its actual local start and end. Events that meet at an endpoint can reuse the same lane. Order simultaneous starts by longest duration, then by their stable order in the source list.
- Show up to three side-by-side lanes in a day column. Keep lane widths consistent across each connected group of overlaps. An event becomes a full-width card again in the next group when it has no conflict.
- Give each card its own hit area. Show the title first and a smaller time range where the height allows it. Clip long text within the card. Tapping the block opens the complete details.
- Show a day overflow affordance when a fourth event, a very short event, or an incomplete response prevents the grid from showing the full set. Use an exact count only for complete data. The affordance opens the Day agenda at that date. The agenda lists every available event independently and offers paging for dense sources.
- An overnight timed event continues into the next column. Mark the clipped edges and keep its real dates and times in details. All-day events occupy their own band and leave timed lanes available.

## All-day band

- Pin the date headings and all-day band while the hours scroll. Give wide screens room for two rows of all-day events and compact screens one row. Keep each multi-day event in a consistent row across the visible dates and show its title once.
- Use local calendar dates with an exclusive end date. An all-day event from Monday through Wednesday ends at Thursday’s boundary. When a span extends outside the visible range, use a continuation marker at the corresponding edge.
- Route crowded dates to Day through the all-day band or day heading. The Day agenda puts all-day events above timed events and uses the same profile filter. A hidden event is still reachable from the agenda, including when a band row is used by a multi-day span.
- Give each visible span a single hit target across its drawn width. An empty part of the band can still open that date’s agenda. A profile filter changes the timed grid, all-day band, and overflow together.

## Native implementation and acceptance

Reuse the existing bounded event snapshot, Schedule lane assignment, and Day agenda. Draw the grid, event cards, and family filters with LVGL primitives and calculate touch targets from the same geometry. Keep the all-day placements in fixed-size arrays and avoid one widget per event or filter. Resolve overlaps before drawing and reuse the resulting layout while scrolling.

| Fixture | Expected result |
| --- | --- |
| Three overlapping events and another event starting at one of their end times | All three are separately tappable. The event that starts at the boundary can reuse a free lane. |
| Four overlaps, repeated titles, and a ten-minute event | The day affordance reaches all events with each event intact. The day count is exact only when the range is complete. |
| One all-day event, a three-day holiday, and a timed overnight event | A fixed all-day band shows the holiday once across three dates. The overnight event stays in the timed grid. |
| More all-day events than fit and a span crossing the visible range | The span marks continuation and the busy dates offer an agenda route. The visible bands stay fixed when swiping the hours. |
| Two shared profiles and an unassigned event | Selecting either shared profile shows the shared event once. The Unassigned chip controls the unassigned event. |
| 1280 × 800, portrait P4, and 480 × 480 S3 | All controls remain reachable, the effective viewport determines the grid, and the compact display can reach every event through Day. |

The parent requirements set the hardware budget for active heap, opening latency, and touch feedback. Repeat the fixtures with both themes, both UK clock changes, and a real dashboard workload before qualifying a firmware release. [Family Calendar requirements and UI plan](https://github.com/jtenniswood/espcontrol/pull/2555)
