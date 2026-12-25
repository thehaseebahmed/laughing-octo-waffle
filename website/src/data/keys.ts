/** `code` is what the browser calls the key, so the drawn key goes down with the real one. */
interface Cap {
  label: string;
  code: string;
  name?: string;
}

const alt = { label: "Alt", code: "Alt" };
const option = { label: "⌥", code: "Alt", name: "Option" };
const ctrl = { label: "Ctrl", code: "Control" };
const command = { label: "⌘", code: "Meta", name: "Command" };
const shift = { label: "Shift", code: "Shift" };
const macShift = { label: "⇧", code: "Shift", name: "Shift" };
const space = { label: "Space", code: "Space" };
const up = { label: "↑", code: "ArrowUp", name: "Up" };
const down = { label: "↓", code: "ArrowDown", name: "Down" };
const enter = { label: "Return", code: "Enter" };
const escape = { label: "Esc", code: "Escape", name: "Escape" };
const k = { label: "K", code: "KeyK" };
const f = { label: "F", code: "KeyF" };
const one = { label: "1", code: "Digit1" };

export const layouts = { mac: "Mac", pc: "Windows and Linux" } as const;
export type Layout = keyof typeof layouts;

export const keys: { does: string; mac: Cap[]; pc: Cap[] }[] = [
  { does: "Open or hide Orlok, from any app", mac: [option, space], pc: [alt, space] },
  { does: "Move through the list", mac: [up, down], pc: [up, down] },
  { does: "Open the marked row", mac: [enter], pc: [enter] },
  { does: "See its other actions", mac: [command, k], pc: [ctrl, k] },
  { does: "Keep it as a favorite", mac: [macShift, command, f], pc: [ctrl, shift, f] },
  { does: "Open your first favorite", mac: [command, one], pc: [ctrl, one] },
  { does: "Clear the search, then hide", mac: [escape], pc: [escape] },
];
