/**
 * Every picture or video of the launcher on the page.
 *
 * To fill a slot, save the file as `src/assets/shots/<id>.png` (or jpg, webp, avif, mp4, webm).
 * Nothing else has to change. `npm run shots` lists the slots that are still empty.
 *
 * Only real captures of the app belong here. An empty slot says that it is empty.
 */
export interface Shot {
  /** Width to height. The slot keeps this shape while it is empty and while the file loads. */
  ratio: readonly [number, number];
  /** What to capture, shown in the slot until the file is there. */
  capture: string;
  /** The size to record at. */
  size: string;
  /** Describes the finished shot to someone who cannot see it. */
  alt: string;
  /** Shown under the shot once it is there: what it is and where it was taken. */
  credit?: string;
  /** The launcher window alone, so its own round corners are kept. */
  window?: true;
}

const panel = { ratio: [750, 475], size: "1500 × 950", window: true } as const;

export const shots = {
  hero: {
    ratio: [16, 10],
    size: "2560 × 1600, video or picture",
    capture: "The shortcut opens Orlok over a real desktop. A name is typed, and the app opens.",
    alt: "Orlok opens over a desktop, finds an app by part of its name and opens it.",
  },
  search: {
    ...panel,
    capture: "Part of a name typed, with the best match marked.",
    alt: "The word notepad typed in Orlok. The Notepad app is the one result, marked in red.",
    credit: "The real app on Windows, 25 December 2026",
  },
  favorites: {
    ...panel,
    capture: "Favorites on top and suggestions under them, after a few days of use.",
    alt: "Orlok's empty search, with favorite apps on top and suggested apps under them.",
  },
  actions: {
    ...panel,
    capture: "The actions menu, open on a favorite.",
    alt: "Orlok's actions menu, open over the list of apps.",
  },
  tray: {
    ratio: [16, 9],
    size: "1600 × 900",
    capture: "The shadow hand in the menu bar or tray, with its menu open.",
    alt: "Orlok's icon in the menu bar, with its menu open.",
  },
  "theme-dark": {
    ...panel,
    capture: "Any search, in the dark theme.",
    alt: "Orlok in its dark theme, with three results for ca.",
  },
  "theme-light": {
    ...panel,
    capture: "The same search, in the light theme.",
    alt: "The same three results in Orlok's light theme.",
    credit: "Both drawn by the app on a Mac, with sample entries",
  },
  "system-macos": {
    ...panel,
    capture: "Orlok on a Mac.",
    alt: "Orlok on a Mac. The letters calcu find the Calculator app.",
    credit: "The real app on macOS, 25 December 2026",
  },
  "system-windows": {
    ...panel,
    capture: "Orlok on Windows.",
    alt: "Orlok on Windows, listing installed apps with their own icons.",
    credit: "The real app on Windows, 25 December 2026",
  },
  "system-linux": {
    ...panel,
    capture: "Orlok on Linux.",
    alt: "Orlok on Linux, listing installed apps with their own icons.",
    credit: "The real app on Linux (X11), 25 December 2026",
  },
} satisfies Record<string, Shot>;

export type ShotId = keyof typeof shots;
