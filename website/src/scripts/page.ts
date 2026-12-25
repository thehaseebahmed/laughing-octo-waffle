import { play, soundSettings, start } from "tonette/vanilla";

const all = <T extends HTMLElement>(selector: string, from: ParentNode = document) => [
  ...from.querySelectorAll<T>(selector),
];
const platform = navigator.platform.toLowerCase();
const onMac = /mac|iphone|ipad/.test(platform);

// The poster is the key: press it, and the stage below hides or comes back, as the launcher does.
const poster = document.querySelector<HTMLButtonElement>(".poster");
const stage = document.querySelector<HTMLElement>("#stage");
if (poster && stage) {
  poster.addEventListener("click", () => {
    const shown = poster.getAttribute("aria-pressed") !== "true";
    poster.setAttribute("aria-pressed", String(shown));
    stage.toggleAttribute("data-hidden", !shown);
    // Lower as it closes. The button says `data-sound="none"`, so it sounds once.
    play("open", shown ? {} : { transpose: -5 });
    const shot = stage.querySelector<HTMLElement>(".shot");
    if (shot) shot.inert = !shown;
  });
}

// The keyboard list shows one layout, the visitor's own first.
const layouts = document.querySelector<HTMLElement>("[data-layouts]");
if (layouts) {
  const picks = all<HTMLButtonElement>("[data-pick]", layouts);
  const show = (layout: string | undefined) => {
    for (const pick of picks) pick.setAttribute("aria-pressed", String(pick.dataset["pick"] === layout));
    for (const caps of all("#keys [data-layout]")) caps.hidden = caps.dataset["layout"] !== layout;
  };
  for (const pick of picks) pick.addEventListener("click", () => show(pick.dataset["pick"]));
  layouts.hidden = false;
  show(onMac ? "mac" : "pc");
}

// A real key press moves the drawn key. Nothing is stopped, so the browser's own shortcuts still work.
const press = (event: KeyboardEvent, down: boolean) => {
  for (const cap of all("[data-code]"))
    if (cap.dataset["code"] === event.code || cap.dataset["code"] === event.key)
      cap.toggleAttribute("data-down", down);
};
const release = () => {
  for (const cap of all("[data-down]")) cap.removeAttribute("data-down");
};
addEventListener("keydown", (event) => press(event, true));
// A Mac sends no keyup for a letter held with Command, so letting go of Command lets go of all.
addEventListener("keyup", (event) => (event.key === "Meta" ? release() : press(event, false)));
addEventListener("blur", release);

// The three systems become tabs. Without this script they stay one under the other.
const list = document.querySelector<HTMLElement>("[data-tabs]");
if (list) {
  const tabs = all<HTMLButtonElement>("[role=tab]", list);
  const panels = all("[data-panel]");
  const select = (at: number, focus = false) => {
    tabs.forEach((tab, i) => {
      tab.setAttribute("aria-selected", String(i === at));
      tab.tabIndex = i === at ? 0 : -1;
      if (focus && i === at) tab.focus();
    });
    panels.forEach((panel, i) => (panel.hidden = i !== at));
  };
  tabs.forEach((tab, i) => {
    tab.addEventListener("click", () => select(i));
    tab.addEventListener("keydown", ({ key }) => {
      const step = { ArrowRight: 1, ArrowLeft: -1 }[key];
      if (step) select((i + step + tabs.length) % tabs.length, true);
    });
    panels[i]?.setAttribute("role", "tabpanel");
    panels[i]?.setAttribute("aria-labelledby", tab.id);
  });
  list.hidden = false;
  select(onMac ? 0 : platform.includes("win") ? 1 : /linux|x11/.test(platform) ? 2 : 0);
}

// Videos play by themselves only while in view, and never for someone who asked for less motion.
if (!matchMedia("(prefers-reduced-motion: reduce)").matches) {
  const seen = new IntersectionObserver(
    (entries) => {
      for (const { target, isIntersecting } of entries) {
        const video = target as HTMLVideoElement;
        if (isIntersecting) void video.play().catch(() => {});
        else video.pause();
      }
    },
    { threshold: 0.4 },
  );
  for (const video of document.querySelectorAll("video")) seen.observe(video);
}

// Sounds, made as they play. Nothing is heard until the first press on the page, and nothing from the demo,
// which runs by itself.
start();
const settings = document.querySelector("[data-sound-settings]");
if (settings) soundSettings(settings);
