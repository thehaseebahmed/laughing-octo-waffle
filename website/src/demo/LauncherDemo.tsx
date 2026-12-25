/**
 * The animated illustration at the top of the page: the shortcut opens Orlok, a name is typed, the app opens.
 * It is drawn, not captured, and says so in its caption. It shows only what works today.
 * The stage, window and row animation come from Stageshow (src/stageshow).
 */
import { CornerDownLeft, Menu, Search } from "lucide-react";
import { torn } from "../lib/torn";
import { Stage } from "../stageshow/stage";
import type { Act } from "../stageshow/act";
import { Collapse } from "../stageshow/motion/Collapse";
import { Bar, Window } from "../stageshow/window";
import chrome from "../assets/demo/chrome.png";
import cmake from "../assets/demo/cmake.png";
import edge from "../assets/demo/edge.png";
import firefox from "../assets/demo/firefox.png";
import htop from "../assets/demo/htop.png";
import orlok from "../assets/demo/orlok.png";
import "./demo.css";

type Scene = { open: boolean; query: string; app: boolean };

/** Where the loop starts and ends, and the still for anyone who asked for less motion. */
const found: Scene = { open: true, query: "fire", app: false };

const apps = [
  { name: "CMake", icon: cmake },
  { name: "Firefox", icon: firefox },
  { name: "Google Chrome", icon: chrome },
  { name: "Htop", icon: htop },
  { name: "Microsoft Edge", icon: edge },
  { name: "Orlok", icon: orlok },
];

const marker = torn({ seed: 5, depth: { left: 3, right: 3 }, steps: { left: 6, right: 6 } });

async function script(a: Act<Scene>) {
  await a.wait(1800);
  await a.key("enter");
  await a.set({ open: false, app: true });
  await a.wait(2400);
  await a.key("cmd+w");
  await a.set({ app: false, query: "" });
  await a.wait(300);
  await a.key("alt+space");
  await a.set({ open: true });
  await a.wait(1100);
  await a.type("query", "fire", { interval: 190 });
  await a.wait(1200);
}

function Launcher({ query, open }: Scene) {
  const matches = (name: string) => name.toLowerCase().includes(query);
  const first = apps.find(({ name }) => matches(name));
  return (
    <div className="od-launcher" data-open={open || undefined}>
      <div className="od-search">
        <Search size={20} strokeWidth={2} />
        <span className="od-query">{query}</span>
        <span className="od-caret" />
        <span className="od-hint" data-hidden={!!query || undefined}>
          Search for apps and commands…
        </span>
      </div>
      <div className="od-head">{query ? "Results" : "Applications"}</div>
      <div className="od-list">
        {apps.map((app) => (
          <Collapse key={app.name} open={matches(app.name)}>
            <div className="od-row" data-selected={app === first || undefined}>
              <img src={app.icon.src} alt="" width={26} height={26} />
              <span className="od-name">
                {app === first && <span className="od-marker" style={{ clipPath: marker }} />}
                <span>{app.name}</span>
              </span>
              <span className="od-kind">Application</span>
            </div>
          </Collapse>
        ))}
      </div>
      <span className="od-menu">
        <Menu size={16} />
      </span>
      <div className="od-footer">
        <b>Open Application</b>
        <kbd>
          <CornerDownLeft size={12} />
        </kbd>
        <span>Actions</span>
        <kbd>⌘</kbd>
        <kbd>K</kbd>
      </div>
    </div>
  );
}

export default function LauncherDemo() {
  return (
    <Stage
      width={960}
      height={600}
      compact={{ below: 620, width: 400, height: 250 }}
      initial={found}
      poster={found}
      script={script}
      theme="dark"
      keys="bottom"
      fill
      className="od-stage"
    >
      {(scene) => (
        <div className="od-desktop">
          <div className="od-menubar">
            <Bar w={34} h={7} tone={5} />
            <Bar w={24} h={6} />
            <Bar w={30} h={6} />
            <span />
            <Bar w={52} h={6} />
          </div>
          <div className="od-app" data-open={scene.app || undefined}>
            <Window
              url="Search or enter address"
              urlShape="pill"
              nav
              style={{ width: "100%", height: "100%" }}
            >
              <div className="od-page">
                <img src={firefox.src} alt="" width={26} height={26} />
                <Bar w="44%" h={34} r={17} tone={2} />
                <div>
                  {[0, 1, 2, 3].map((tile) => (
                    <Bar key={tile} w={72} h={54} r={10} tone={1} />
                  ))}
                </div>
              </div>
            </Window>
          </div>
          <Launcher {...scene} />
        </div>
      )}
    </Stage>
  );
}
