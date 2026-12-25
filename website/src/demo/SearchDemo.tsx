/** Part of a name is typed, and the best match is marked. */
import { Search } from "lucide-react";
import { Stage } from "../stageshow/stage";
import type { Act } from "../stageshow/act";
import { Collapse } from "../stageshow/motion/Collapse";
import { Head, Row, type Icon } from "./parts";

type Scene = { query: string };
const done: Scene = { query: "chr" };

const apps: { name: string; icon: Icon }[] = [
  { name: "CMake", icon: "cmake" },
  { name: "Firefox", icon: "firefox" },
  { name: "Google Chrome", icon: "chrome" },
  { name: "Microsoft Edge", icon: "edge" },
];

async function script(a: Act<Scene>) {
  await a.wait(2600);
  await a.set({ query: "" });
  await a.wait(1400);
  await a.type("query", "chr", { interval: 260 });
}

export default function SearchDemo() {
  return (
    <Stage width={500} height={317} initial={done} poster={done} script={script} theme="dark" fill>
      {({ query }) => {
        const hits = apps.filter(({ name }) => name.toLowerCase().includes(query));
        return (
          <div className="od-desktop">
            <div className="od-panel">
              <div className="od-search">
                <Search size={18} />
                <span className="od-query">{query}</span>
                <span className="od-caret" />
                <span className="od-hint" data-hidden={!!query || undefined}>
                  Search for apps and commands…
                </span>
              </div>
              <Head>{query ? "Results" : "Applications"}</Head>
              {apps.map((app) => (
                <Collapse key={app.name} open={hits.includes(app)}>
                  <Row {...app} kind="Application" selected={app === hits[0]} />
                </Collapse>
              ))}
            </div>
          </div>
        );
      }}
    </Stage>
  );
}
