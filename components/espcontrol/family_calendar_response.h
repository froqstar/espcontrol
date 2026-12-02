#pragma once

#include <string_view>

#include "family_calendar_events.h"

namespace espcontrol::family_calendar {

constexpr size_t MAX_RESPONSE_BYTES = 3500;
constexpr size_t MAX_RESPONSE_EVENTS = 32;

// Ask HA to project summaries before JSON encoding them for the native API.
// Measure the escaped length (including non-ASCII and control characters)
// so one busy source cannot fill the ESPHome receive/JSON buffer. The prefix
// also stops HA's template engine from interpreting the result as an object.
// A row is start|end|status|title, with line breaks stripped from the title.
inline constexpr char RESPONSE_TEMPLATE[] = R"jinja(
{%- set sources = response.values() | list -%}
{%- if sources | count != 1 or sources[0].events is not defined -%}
FC1E
{%- else -%}
{%- set all_events = sources[0].events -%}
{%- set events = all_events[offset:offset + 33] if offset is defined else all_events -%}
{%- if offset is defined -%}
  {{- 'FCP1 ' ~ ((all_events | to_json | sha256)[:16]) ~ '\n' -}}
{%- endif -%}
{%- set result = namespace(rows='', full=false) -%}
{%- for event in events[:32] if not result.full -%}
  {%- set title = (event.summary | default('', true) | string)[:96]
      | replace('\r', ' ') | replace('\n', ' ') | replace('\x00', '') -%}
  {%- set line = event.start ~ '|' ~ event.end ~ '|'
      ~ ('T' if event.status | default('') == 'tentative' else '-')
      ~ '|' ~ title ~ '\n' -%}
  {%- set candidate = result.rows ~ line -%}
  {%- if (candidate | to_json(ensure_ascii=true) | length) > 3500 -%}
    {%- set result.full = true -%}
  {%- else -%}
    {%- set result.rows = candidate -%}
  {%- endif -%}
{%- endfor -%}
{{- ('FC1P' if result.full or events | count > 32 else 'FC1C') ~ '\n' ~ result.rows ~ '.' -}}
{%- endif -%}
)jinja";

enum class Coverage { COMPLETE, PARTIAL, MALFORMED };

// Decode into scratch storage. The caller publishes the scratch snapshot only
// after the whole payload has been checked. A missing end marker is malformed.
template<typename Snapshot>
Coverage decode_response(std::string_view payload, uint8_t source, uint8_t profiles, Snapshot &scratch) {
  if (payload.size() < 6 || payload.size() > MAX_RESPONSE_BYTES || payload.back() != '.' ||
      (payload.substr(0, 5) != "FC1C\n" && payload.substr(0, 5) != "FC1P\n")) {
    return Coverage::MALFORMED;
  }
  bool partial = payload[3] == 'P';
  payload.remove_prefix(5);
  payload.remove_suffix(1);
  for (size_t rows = 0; !payload.empty(); ++rows) {
    const auto newline = payload.find('\n');
    if (rows == MAX_RESPONSE_EVENTS || newline == std::string_view::npos) return Coverage::MALFORMED;
    const auto line = payload.substr(0, newline);
    payload.remove_prefix(newline + 1);
    const auto first = line.find('|');
    if (first == std::string_view::npos) return Coverage::MALFORMED;
    const auto second = line.find('|', first + 1);
    if (second == std::string_view::npos || line.size() - second < 3 || line[second + 2] != '|') {
      return Coverage::MALFORMED;
    }
    Event event;
    event.source = source;
    event.profiles = profiles;
    const char status = line[second + 1];
    if ((status != '-' && status != 'T') ||
        !parse_event_interval(line.substr(0, first), line.substr(first + 1, second - first - 1), event)) {
      return Coverage::MALFORMED;
    }
    event.tentative = status == 'T';
    const auto appended = scratch.append(event, line.substr(second + 3));
    if (appended == AppendResult::INVALID) return Coverage::MALFORMED;
    if (appended == AppendResult::NO_SPACE) partial = true;
  }
  return partial ? Coverage::PARTIAL : Coverage::COMPLETE;
}

}  // namespace espcontrol::family_calendar
