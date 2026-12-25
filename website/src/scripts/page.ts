import { isMuted, play, setMuted, start } from "tonette/vanilla";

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
    const demo = stage.querySelector<HTMLElement>(".demo");
    if (demo) demo.inert = !shown;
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

// Sounds, made as they play. Nothing is heard until the first press on the page, and nothing from the demo,
// which runs by itself.
start();

// The header's switch. The choice is kept in the visitor's browser.
const sound = document.querySelector<HTMLButtonElement>("[data-sound-switch]");
if (sound) {
  const label = () => (sound.textContent = isMuted() ? "Sound off" : "Sound on");
  sound.addEventListener("click", () => {
    setMuted(!isMuted());
    label();
    play("toggle"); // Silent when it has just been turned off.
  });
  label();
  sound.hidden = false;
}
