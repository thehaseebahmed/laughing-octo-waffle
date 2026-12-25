/** Adding an app to the favorites: it moves to the top of the empty search. */
import { Search } from "lucide-react";
import { Stage } from "../stageshow/stage";
import type { Act } from "../stageshow/act";
import { Collapse } from "../stageshow/motion/Collapse";
import { Head, Row } from "./parts";

type Scene = { added: boolean; selected: "Firefox" | "Google Chrome" };
const done: Scene = { added: true, selected: "Google Chrome" };

async function script(a: Act<Scene>) {
  await a.wait(2400);
  await a.key("cmd+shift+f");
  await a.set({ added: false });
  await a.wait(1800);
  await a.key("cmd+shift+f");
  await a.set({ added: true });
}

export default function FavoritesDemo() {
  return (
    <Stage
      width={500}
      height={317}
      initial={done}
      poster={done}
      script={script}
      theme="dark"
      keys="bottom-right"
      fill
    >
      {({ added, selected }) => (
        <div className="od-desktop">
          <div className="od-panel">
            <div className="od-search">
              <Search size={18} />
              <span className="od-caret" />
              <span className="od-hint">Search for apps and commands…</span>
            </div>
            <Head>Favorites</Head>
            <Row icon="firefox" name="Firefox" kind="Application" />
            <Collapse open={added}>
              <Row
                icon="chrome"
                name="Google Chrome"
                kind="Application"
                selected={selected === "Google Chrome"}
              />
            </Collapse>
            <Head>Suggestions</Head>
            <Row icon="command" name="Clipboard History" kind="Command" />
            <Collapse open={!added}>
              <Row
                icon="chrome"
                name="Google Chrome"
                kind="Application"
                selected={selected === "Google Chrome"}
              />
            </Collapse>
            <Row icon="command" name="Search Quicklinks" kind="Command" />
          </div>
        </div>
      )}
    </Stage>
  );
}
