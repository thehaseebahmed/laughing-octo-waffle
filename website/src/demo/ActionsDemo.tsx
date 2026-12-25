/** The actions menu of a favorite, opened and gone through with the arrow keys. */
import { Search } from "lucide-react";
import { Stage } from "../stageshow/stage";
import type { Act } from "../stageshow/act";
import { Head, Keys, Name, Row } from "./parts";

type Scene = { open: boolean; at: number };
const shown: Scene = { open: true, at: 0 };

const actions = [
  { name: "Open Application", caps: ["↵"] },
  { name: "Remove from Favorites", caps: ["⌘", "⇧", "F"] },
  { name: "Move Favorite Down", caps: ["⌘", "⌥", "↓"] },
  { name: "Hide from Search", caps: ["⌘", "⇧", "H"] },
];

async function script(a: Act<Scene>) {
  await a.wait(1400);
  for (const at of [1, 2, 3]) {
    await a.key("down");
    await a.set({ at });
    await a.wait(700);
  }
  await a.key("esc");
  await a.set({ open: false });
  await a.wait(1100);
  await a.key("cmd+k");
  await a.set({ open: true, at: 0 });
}

export default function ActionsDemo() {
  return (
    <Stage
      width={500}
      height={317}
      initial={shown}
      poster={shown}
      script={script}
      theme="dark"
      keys="bottom-left"
      fill
    >
      {({ open, at }) => (
        <div className="od-desktop">
          <div className="od-panel">
            <div className="od-search">
              <Search size={18} />
              <span className="od-caret" />
              <span className="od-hint">Search for apps and commands…</span>
            </div>
            <Head>Favorites</Head>
            <Row icon="firefox" name="Firefox" kind="Application" selected marked={!open} />
            <Row icon="chrome" name="Google Chrome" kind="Application" />
          </div>
          <div className="od-actions" data-open={open || undefined}>
            <Head>Firefox</Head>
            {actions.map(({ name, caps }, i) => (
              <div key={name} className="od-row" data-selected={i === at || undefined}>
                <Name on={i === at}>{name}</Name>
                <Keys caps={caps} />
              </div>
            ))}
            <p>Search for actions…</p>
          </div>
        </div>
      )}
    </Stage>
  );
}
