/** The icon in the menu bar: its menu opens the launcher. */
import { Search } from "lucide-react";
import { Stage } from "../stageshow/stage";
import type { Act } from "../stageshow/act";
import { Bar } from "../stageshow/window";
import mark from "../../../assets/icon/macos/orlokTemplate@2x.png";
import { Row } from "./parts";

type Scene = { menu: boolean; over: boolean; launcher: boolean };
const shown: Scene = { menu: true, over: true, launcher: false };

async function script(a: Act<Scene>) {
  await a.wait(1600);
  await a.click("open");
  await a.set({ menu: false, over: false, launcher: true });
  await a.wait(1900);
  await a.key("esc");
  await a.set({ launcher: false });
  await a.wait(500);
  await a.click("tray");
  await a.set({ menu: true });
  await a.move("open");
  await a.set({ over: true });
}

export default function TrayDemo() {
  return (
    <Stage
      width={500}
      height={281}
      initial={shown}
      poster={shown}
      script={script}
      cursor={{ at: "open", idle: false }}
      theme="dark"
      keys="bottom-right"
      fill
    >
      {({ menu, over, launcher }) => (
        <div className="od-desktop">
          <div className="od-menubar">
            <Bar w={34} h={7} tone={5} />
            <Bar w={24} h={6} />
            <span />
            <span className="od-tray" data-target="tray" data-open={menu || undefined}>
              <img src={mark.src} alt="" width={20} height={20} />
            </span>
            <Bar w={52} h={6} />
          </div>
          <div className="od-traymenu" data-open={menu || undefined}>
            <span data-target="open" data-over={over || undefined}>
              Open Orlok
            </span>
            <hr />
            <span>Quit Orlok</span>
          </div>
          <div className="od-panel od-summoned" data-open={launcher || undefined}>
            <div className="od-search">
              <Search size={18} />
              <span className="od-caret" />
              <span className="od-hint">Search for apps and commands…</span>
            </div>
            <Row icon="firefox" name="Firefox" kind="Application" selected />
            <Row icon="chrome" name="Google Chrome" kind="Application" />
          </div>
        </div>
      )}
    </Stage>
  );
}
