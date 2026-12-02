import type { CardRegistry } from "../application/card_registry";
import { cardContractAllowInSubpage, cardContractCardLabel, cardContractDefaultConfig } from "../generated/card_contract";
import { configOptionValue, setConfigOptionValue } from "../model/config_primitives";

const TYPE = "family_calendar";
const SOURCES = "calendar_sources";
const START_VIEW = "calendar_view";
const WEEK_START = "calendar_week_start";
const SCHEDULE_DAYS = "calendar_schedule_days";
const ADDITIONAL_LIMIT = 7;

const PREFERENCES: Array<{ key: string; label: string; options: [string, string][] }> = [
  { key: START_VIEW, label: "Starting view", options: [["", "Automatic"], ["day", "Day"], ["week", "Week"], ["month", "Month"], ["schedule", "Schedule"]] },
  { key: WEEK_START, label: "Week starts on", options: [["", "Monday"], ["sunday", "Sunday"]] },
  { key: SCHEDULE_DAYS, label: "Maximum days in Schedule", options: [["", "Automatic"], ["1", "1 day"], ["2", "2 days"],
    ["3", "3 days"], ["4", "4 days"], ["5", "5 days"], ["6", "6 days"], ["7", "7 days"]] },
];

function validCalendar(value: string): boolean {
  return /^calendar\.[a-z0-9_]{1,87}$/.test(value);
}

export function registerFamilyCalendarCard(registry: CardRegistry, supported: () => boolean): void {
  registry.register("family_calendar", {
    label: () => cardContractCardLabel(TYPE),
    isAvailable: supported,
    allowInSubpage: () => cardContractAllowInSubpage(TYPE),
    defaultConfig: () => cardContractDefaultConfig(TYPE),
    onSelect: button => Object.assign(button, cardContractDefaultConfig(TYPE)),
    cardMetadata: { preview: { badge: "calendar" } },
    renderSettings(panel, button, _slot, helpers) {
      const calendarFields = document.createElement("div");
      helpers.markCardPrimaryField(calendarFields, "entity");
      panel.appendChild(calendarFields);
      const primary = helpers.renderCardEntityField(calendarFields, button, helpers, {
        entity: {
          label: "Calendar",
          domains: ["calendar"],
          placeholder: "calendar.family",
          requiredMessage: "Choose a Home Assistant calendar before saving.",
        },
      });
      helpers.requireEntityDomain(primary.input, ["calendar"], "Choose a calendar entity (calendar.*).");
      primary.input.maxLength = 96;

      const additional = document.createElement("div");
      calendarFields.appendChild(additional);
      const inputs: HTMLInputElement[] = [];
      const initial = configOptionValue(button.options, SOURCES).split("|").filter(validCalendar);
      const syncSources = () => {
        const selected = new Set([primary.input.value.trim()]);
        const entities: string[] = [];
        for (const input of inputs) {
          const value = input.value.trim();
          if (!validCalendar(value) || selected.has(value)) continue;
          selected.add(value);
          entities.push(value);
        }
        button.options = setConfigOptionValue(button.options, SOURCES, entities.join("|"));
        helpers.saveField("options", button.options);
      };
      const addSource = (value: string) => {
        const extra = helpers.renderCardEntityField(additional, button, helpers, {
          entity: {
            label: "Additional calendar",
            idSuffix: "calendar-" + (inputs.length + 2),
            value,
            domains: ["calendar"],
            bindName: "",
            placeholder: "calendar.school",
          },
        });
        extra.input.maxLength = 96;
        helpers.requireEntityDomain(extra.input, ["calendar"], "Choose a calendar entity (calendar.*).");
        inputs.push(extra.input);
        extra.input.addEventListener("change", () => {
          syncSources();
          if (inputs.length < ADDITIONAL_LIMIT && inputs.every(input => input.value.trim())) addSource("");
        });
      };
      initial.slice(0, ADDITIONAL_LIMIT).forEach(addSource);
      if (inputs.length < ADDITIONAL_LIMIT) addSource("");
      primary.input.addEventListener("change", syncSources);

      for (const { key, label, options } of PREFERENCES) {
        helpers.renderCardModeSelector(panel, button, helpers, {
          mode: {
            label,
            idSuffix: key.replaceAll("_", "-"),
            options,
            value: configOptionValue(button.options, key),
            onChange(this: HTMLSelectElement) {
              button.options = setConfigOptionValue(button.options, key, this.value);
              helpers.saveField("options", button.options);
            },
          },
        });
      }
    },
    renderPreview(button, helpers) {
      return {
        iconHtml: '<span class="mdi mdi-clock" aria-hidden="true"></span>',
        labelHtml: helpers.escHtml(button.label || "Family Calendar"),
        labelEditable: true,
      };
    },
  });
}
