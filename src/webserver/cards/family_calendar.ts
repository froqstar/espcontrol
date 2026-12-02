import type { CardRegistry } from "../application/card_registry";
import { cardContractAllowInSubpage, cardContractCardLabel, cardContractDefaultConfig } from "../generated/card_contract";
import { configOptionEnabled, configOptionValue, setConfigOption, setConfigOptionValue } from "../model/config_primitives";
import { CALENDAR_PROFILES, CALENDAR_SOURCE_PROFILES, CALENDAR_WRITABLE_SOURCES, MAX_CALENDAR_PROFILES,
  calendarAssignmentAt, calendarProfileName, decodeCalendarProfiles, encodeCalendarProfiles,
  type CalendarProfile } from "../model/family_calendar_profiles";

const TYPE = "family_calendar";
const SOURCES = "calendar_sources";
const START_VIEW = "calendar_view";
const WEEK_START = "calendar_week_start";
const SCHEDULE_DAYS = "calendar_schedule_days";
const SHOW_NEXT = "calendar_show_next";
const ADDITIONAL_LIMIT = 7;
const PROFILE_COLOURS = ["438BE0", "B76ED6", "3D9E7C", "CC8144", "D76777", "7F82DA", "D49C42", "479BA7"];

const PREFERENCES: Array<{ key: string; label: string; options: [string, string][] }> = [
  { key: START_VIEW, label: "Starting view", options: [["", "Automatic"], ["day", "Day"], ["schedule", "Multi Day"], ["month", "Month"]] },
  { key: WEEK_START, label: "Week starts on", options: [["", "Monday"], ["sunday", "Sunday"]] },
  { key: SCHEDULE_DAYS, label: "Maximum days in Multi Day", options: [["", "Automatic"], ["1", "1 day"], ["2", "2 days"],
    ["3", "3 days"], ["4", "4 days"], ["5", "5 days"], ["6", "6 days"], ["7", "7 days"]] },
];

function validCalendar(value: string): boolean {
  return /^calendar\.[a-z0-9_]{1,87}$/.test(value);
}

export function registerFamilyCalendarCard(registry: CardRegistry, supported: () => boolean, supportsWrite: () => boolean): void {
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
          rerender: false,
        },
      });
      helpers.requireEntityDomain(primary.input, ["calendar"], "Choose a calendar entity (calendar.*).");
      primary.input.maxLength = 96;

      const additional = document.createElement("div");
      calendarFields.appendChild(additional);
      const inputs: HTMLInputElement[] = [];
      const initial = configOptionValue(button.options, SOURCES).split("|").filter(validCalendar);
      const profiles = decodeCalendarProfiles(configOptionValue(button.options, CALENDAR_PROFILES));
      const storedAssignments = configOptionValue(button.options, CALENDAR_SOURCE_PROFILES);
      const writable = new Set(configOptionValue(button.options, CALENDAR_WRITABLE_SOURCES).split("|").filter(validCalendar));
      const assignment = new Map<string, Set<CalendarProfile>>();
      [primary.input.value, ...initial].forEach((entity, index) => {
        const mask = calendarAssignmentAt(storedAssignments, index);
        assignment.set(entity, new Set(profiles.filter((_, profile) => mask & (1 << profile))));
      });
      const group = helpers.disclosureSection("Family profiles", helpers.idPrefix + "calendar-profiles", false);
      panel.appendChild(group.panel);
      const profileRows = document.createElement("div");
      const addProfile = document.createElement("button");
      addProfile.type = "button";
      addProfile.className = "sp-secondary-btn";
      addProfile.textContent = "Add profile";
      const sources = document.createElement("div");
      group.section.append(profileRows, addProfile, sources);

      const selectedCalendars = () => Array.from(new Set([primary.input, ...inputs]
        .map(input => input.value.trim()).filter(validCalendar)));
      const saveProfiles = () => {
        const named = profiles.filter(profile => profile.name);
        button.options = setConfigOptionValue(button.options, CALENDAR_PROFILES, encodeCalendarProfiles(named));
        const masks = selectedCalendars().map(entity => named.reduce((mask, profile, index) =>
          assignment.get(entity)?.has(profile) ? mask | (1 << index) : mask, 0));
        button.options = setConfigOptionValue(button.options, CALENDAR_SOURCE_PROFILES,
          masks.some(Boolean) ? masks.map(mask => mask.toString(16).padStart(2, "0")).join("") : "");
        button.options = setConfigOptionValue(button.options, CALENDAR_WRITABLE_SOURCES,
          selectedCalendars().filter(entity => writable.has(entity)).join("|"));
        helpers.saveField("options", button.options);
      };
      const renderAssignments = () => {
        sources.replaceChildren();
        selectedCalendars().forEach((entity, sourceIndex) => {
          const section = document.createElement("fieldset");
          section.className = "sp-calendar-profile-source";
          const heading = document.createElement("legend");
          heading.className = "sp-field-label";
          heading.textContent = entity;
          section.appendChild(heading);
          if (supportsWrite()) {
            const access = helpers.toggleRow("Allow editing on this panel",
              `${helpers.idPrefix}calendar-source-write-${sourceIndex}`, writable.has(entity));
            access.input.addEventListener("change", () => {
              if (access.input.checked) writable.add(entity);
              else writable.delete(entity);
              saveProfiles();
            });
            section.appendChild(access.row);
          } else {
            const access = document.createElement("div");
            access.className = "sp-field-hint";
            access.textContent = "Read-only";
            section.appendChild(access);
          }
          const assigned = assignment.get(entity) || new Set<CalendarProfile>();
          assignment.set(entity, assigned);
          profiles.forEach((profile, index) => {
            if (!profile.name) return;
            const toggle = helpers.toggleRow(profile.name,
              `${helpers.idPrefix}calendar-profile-source-${sourceIndex}-${index}`, assigned.has(profile));
            toggle.input.addEventListener("change", () => {
              if (toggle.input.checked) assigned.add(profile);
              else assigned.delete(profile);
              saveProfiles();
            });
            section.appendChild(toggle.row);
          });
          sources.appendChild(section);
        });
      };
      const renderProfiles = () => {
        profileRows.replaceChildren();
        profiles.forEach((profile, index) => {
          const id = `${helpers.idPrefix}calendar-profile-${index + 1}`;
          const name = helpers.textField(`Profile ${index + 1} name`, `${id}-name`, profile.name, "e.g. Alex", "", false);
          name.input.maxLength = 31;
          name.input.addEventListener("change", () => {
            const proposed = calendarProfileName(name.input.value);
            const key = (value: string) => value.normalize("NFC").toUpperCase().toLowerCase();
            if (proposed && profiles.some(other => other !== profile && key(other.name) === key(proposed))) {
              name.input.setCustomValidity("Choose a unique profile name.");
              name.input.reportValidity();
              name.input.value = profile.name;
              name.input.setCustomValidity("");
              return;
            }
            name.input.value = profile.name = proposed;
            saveProfiles();
            renderAssignments();
          });
          const colour = document.createElement("input");
          colour.type = "color";
          colour.className = "sp-calendar-profile-colour";
          colour.id = `${id}-colour`;
          colour.value = `#${profile.colour}`;
          colour.addEventListener("change", () => {
            profile.colour = colour.value.slice(1).toUpperCase();
            saveProfiles();
          });
          const remove = document.createElement("button");
          remove.type = "button";
          remove.className = "sp-secondary-btn";
          remove.textContent = "Remove";
          remove.setAttribute("aria-label", `Remove profile ${index + 1}`);
          remove.addEventListener("click", () => {
            profiles.splice(index, 1);
            for (const assigned of assignment.values()) assigned.delete(profile);
            saveProfiles();
            renderProfiles();
            renderAssignments();
          });
          const controls = document.createElement("div");
          controls.className = "sp-color-row";
          controls.append(helpers.fieldLabel(`Profile ${index + 1} colour`, colour.id), colour, remove);
          profileRows.append(name.field, controls);
        });
        addProfile.disabled = profiles.length >= MAX_CALENDAR_PROFILES;
      };
      addProfile.addEventListener("click", () => {
        if (profiles.length >= MAX_CALENDAR_PROFILES) return;
        const colour = PROFILE_COLOURS.find(colour => !profiles.some(profile => profile.colour === colour)) || PROFILE_COLOURS[0]!;
        profiles.push({ name: "", colour });
        renderProfiles();
        profileRows.querySelector<HTMLInputElement>(`#${helpers.idPrefix}calendar-profile-${profiles.length}-name`)?.focus();
      });
      const syncSources = () => {
        button.options = setConfigOptionValue(button.options, SOURCES, selectedCalendars()
          .filter(entity => entity !== primary.input.value.trim()).join("|"));
        saveProfiles();
        renderAssignments();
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
      renderProfiles();
      renderAssignments();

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
      const preview = helpers.toggleRow("Show next event on wide cards", helpers.idPrefix + "calendar-show-next",
        configOptionEnabled(button.options, SHOW_NEXT));
      preview.input.addEventListener("change", () => {
        button.options = setConfigOption(button.options, SHOW_NEXT, preview.input.checked);
        helpers.saveField("options", button.options);
      });
      panel.appendChild(preview.row);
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
