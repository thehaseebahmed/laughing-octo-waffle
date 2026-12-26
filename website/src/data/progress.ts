/**
 * What runs where. Keep it true to the port's pull requests:
 * "works" means its tests drove the real app on that system and passed. "partly" means only some of it, or for
 * Wayland only some desktops: it has been seen in sway and GNOME, not in KDE or Hyprland.
 */
export const states = {
  works: "works",
  testing: "testing",
  partly: "partly",
  untried: "untried",
} as const;
export type State = keyof typeof states;

export const systems = ["macOS", "Windows", "Linux X11", "Linux Wayland"] as const;

export const checked = "25 December 2026";

export const today: { feature: string; on: readonly [State, State, State, State] }[] = [
  { feature: "Find and open apps", on: ["works", "works", "works", "untried"] },
  { feature: "Real app icons", on: ["works", "works", "works", "untried"] },
  { feature: "Shortcut from any app", on: ["works", "works", "works", "partly"] },
  { feature: "Dark and light", on: ["works", "works", "works", "untried"] },
  { feature: "Favorites and learning", on: ["works", "works", "works", "untried"] },
  { feature: "Menu bar and tray icon", on: ["works", "works", "works", "untried"] },
  { feature: "Calculator, units, dates, money", on: ["works", "works", "works", "partly"] },
  { feature: "Settings window", on: ["works", "works", "works", "partly"] },
  { feature: "Clipboard history", on: ["works", "works", "works", "partly"] },
  { feature: "Emoji and symbols", on: ["works", "works", "works", "untried"] },
  { feature: "File search", on: ["works", "works", "works", "untried"] },
  { feature: "Web search and quicklinks", on: ["works", "works", "works", "untried"] },
  { feature: "System actions", on: ["partly", "partly", "partly", "untried"] },
];

/** In the order they will be built. */
export const next: { feature: string; limit?: string }[] = [
  { feature: "Custom commands" },
  { feature: "Snippets" },
  { feature: "Window switcher", limit: "some Wayland desktops only" },
  { feature: "Window management", limit: "not on Wayland" },
  { feature: "Notes" },
  { feature: "AI integration" },
  { feature: "Dictation" },
  { feature: "Over-the-air updates" },
];
