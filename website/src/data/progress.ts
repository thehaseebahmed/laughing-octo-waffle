/**
 * What runs where. Keep it true to the port's pull requests:
 * "works" means its tests drove the real app on that system and passed.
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
  { feature: "Favorites and learning", on: ["testing", "testing", "works", "untried"] },
  { feature: "Menu bar and tray icon", on: ["testing", "testing", "works", "untried"] },
];

/** In the order they will be built. */
export const next: { feature: string; limit?: string }[] = [
  { feature: "Calculator" },
  { feature: "Settings window" },
  { feature: "Clipboard history", limit: "some Wayland desktops only" },
  { feature: "Emoji and symbols" },
  { feature: "File search" },
  { feature: "Quicklinks" },
  { feature: "Custom commands" },
  { feature: "System actions" },
  { feature: "Snippets" },
  { feature: "Window switcher", limit: "some Wayland desktops only" },
  { feature: "Window management", limit: "not on Wayland" },
  { feature: "Notes" },
];
