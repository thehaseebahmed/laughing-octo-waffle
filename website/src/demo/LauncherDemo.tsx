/**
 * The demo at the top of the page. In one loop it opens an app, searches the web, works out a sum and a sum
 * of money, and finds something in the clipboard history.
 */
import { ArrowLeft, ArrowRight, ChevronDown, RotateCw, Search } from "lucide-react";
import { Stage } from "../stageshow/stage";
import type { Act } from "../stageshow/act";
import { Collapse } from "../stageshow/motion/Collapse";
import { Bar, Window } from "../stageshow/window";
import { Footer, Glyph, Head, icons, Name, Row, type Icon } from "./parts";

type Scene = {
  open: boolean;
  view: "root" | "clips";
  query: string;
  clip: number;
  app: "" | "firefox" | "web";
};

/** Where the loop starts and ends, and the still for anyone who asked for less motion. */
const found: Scene = { open: true, view: "root", query: "fire", clip: 0, app: "" };

const apps: { name: string; icon: Icon; kind: string }[] = [
  { name: "CMake", icon: "cmake", kind: "Application" },
  { name: "Firefox", icon: "firefox", kind: "Application" },
  { name: "Google Chrome", icon: "chrome", kind: "Application" },
  { name: "Htop", icon: "htop", kind: "Application" },
  { name: "Microsoft Edge", icon: "edge", kind: "Application" },
  { name: "Orlok", icon: "orlok", kind: "Application" },
  { name: "Clipboard History", icon: "command", kind: "Command" },
];
const links = ["Google", "Wikipedia", "YouTube"];

const answers: Record<string, { from: string; what: string; to: string; unit: string; note?: string }> = {
  "20% off 1,249": { from: "20% off 1,249", what: "Expression", to: "999.2", unit: "Discounted" },
  "€20 to pounds": {
    from: "20 EUR",
    what: "Euro",
    to: "17.17 GBP",
    unit: "British Pound",
    note: "Updated today at 2:31 AM",
  },
};

const clips: { icon: Icon; line: string; text: string; type: string }[] = [
  {
    icon: "text",
    line: "The night train leaves at…",
    text: "The night train leaves at 19:34 from platform 15 and arrives in Berlin at 6:58.",
    type: "Text",
  },
  {
    icon: "link",
    line: "example.com/recipes/tomato…",
    text: "example.com/recipes/tomato-soup",
    type: "Link",
  },
  { icon: "mail", line: "anna@example.com", text: "anna@example.com", type: "Email" },
  { icon: "text", line: "Locker 214, second row", text: "Locker 214, second row", type: "Text" },
];

async function back(a: Act<Scene>) {
  await a.key("esc");
  await a.set({ view: "root", query: "", clip: 0 });
  await a.wait(300);
}

async function summon(a: Act<Scene>) {
  await a.key("alt+space");
  await a.set({ open: true, app: "", query: "" });
  await a.wait(500);
}

async function script(a: Act<Scene>) {
  // An app
  await a.wait(1400);
  await a.key("enter");
  await a.set({ open: false, app: "firefox" });
  await a.wait(1600);
  await summon(a);

  // The web
  await a.type("query", "night trains", { interval: 90 });
  await a.wait(1200);
  await a.key("enter");
  await a.set({ open: false, app: "web" });
  await a.wait(1800);
  await summon(a);

  // A sum, and then money
  await a.type("query", "20% off 1,249", { interval: 90 });
  await a.wait(1900);
  await back(a);
  await a.type("query", "€20 to pounds", { interval: 90 });
  await a.wait(2100);
  await back(a);

  // The clipboard
  await a.type("query", "clip", { interval: 150 });
  await a.wait(800);
  await a.key("enter");
  await a.set({ view: "clips", query: "" });
  await a.wait(1400);
  await a.key("down");
  await a.set({ clip: 1 });
  await a.wait(1600);
  await back(a);

  await a.type("query", "fire", { interval: 170 });
  await a.wait(600);
}

function Root({ query }: { query: string }) {
  const answer = answers[query];
  const hits = apps.filter(
    ({ name, kind }) => (query || kind === "Application") && name.toLowerCase().includes(query),
  );
  const first = hits[0]?.name ?? links[0];
  if (answer)
    return (
      <>
        <Head>Calculator</Head>
        <div className="od-card">
          <div>
            <b>{answer.from}</b>
            <small>{answer.what}</small>
          </div>
          <ArrowRight size={18} />
          <div>
            <b>
              <Name on>{answer.to}</Name>
            </b>
            <small>{answer.unit}</small>
          </div>
          {answer.note && (
            <p>
              {answer.note} <RotateCw size={11} />
            </p>
          )}
        </div>
      </>
    );
  return (
    <>
      {(!query || hits.length > 0) && <Head>{query ? "Results" : "Applications"}</Head>}
      {apps.map((app) => (
        <Collapse key={app.name} open={hits.includes(app)}>
          <Row {...app} selected={app.name === first} />
        </Collapse>
      ))}
      {query && (
        <>
          <Head>Use “{query}” with…</Head>
          {links.map((name) => (
            <Row key={name} icon="link" name={name} kind="Quicklink" selected={name === first} />
          ))}
        </>
      )}
    </>
  );
}

function Clips({ at }: { at: number }) {
  const clip = clips[at]!;
  return (
    <div className="od-split">
      <div>
        <Head>Today</Head>
        {clips.map(({ icon, line }, i) => (
          <div key={line} className="od-row" data-selected={i === at || undefined}>
            <Glyph icon={icon} />
            <Name on={i === at}>{line}</Name>
          </div>
        ))}
      </div>
      <div className="od-preview">
        <p>{clip.text}</p>
        <Head>Information</Head>
        <dl>
          <dt>Type</dt>
          <dd>{clip.type}</dd>
          <dt>Characters</dt>
          <dd>{clip.text.length}</dd>
          <dt>Words</dt>
          <dd>{clip.text.split(" ").length}</dd>
        </dl>
      </div>
    </div>
  );
}

function Launcher({ open, view, query, clip }: Scene) {
  const inClips = view === "clips";
  const action = inClips
    ? "Paste to Firefox"
    : answers[query]
      ? "Copy Answer"
      : query && !apps.some(({ name }) => name.toLowerCase().includes(query))
        ? "Open Quicklink"
        : query.startsWith("clip")
          ? "Open Command"
          : "Open Application";
  return (
    <div className="od-launcher" data-open={open || undefined}>
      <div className="od-search">
        {inClips ? <ArrowLeft size={20} /> : <Search size={20} />}
        <span className="od-query">{query}</span>
        <span className="od-caret" />
        <span className="od-hint" data-hidden={!!query || undefined}>
          {inClips ? "Search clipboard history…" : "Search for apps and commands…"}
        </span>
        {inClips && (
          <span className="od-filter">
            All Types <ChevronDown size={12} />
          </span>
        )}
      </div>
      <div className="od-body">{inClips ? <Clips at={clip} /> : <Root query={query} />}</div>
      <Footer action={action} />
    </div>
  );
}

function Browser({ app }: { app: Scene["app"] }) {
  return (
    <div className="od-app" data-open={app !== "" || undefined}>
      <Window
        url={app === "web" ? "google.com/search?q=night+trains" : "Search or enter address"}
        urlShape="pill"
        nav
        style={{ width: "100%", height: "100%" }}
      >
        {app === "web" ? (
          <div className="od-results">
            <span>night trains</span>
            {[46, 58, 40].map((width) => (
              <div key={width}>
                <Bar w={`${width}%`} h={12} tone={5} />
                <Bar w="82%" h={7} />
                <Bar w="70%" h={7} />
              </div>
            ))}
          </div>
        ) : (
          <div className="od-page">
            <img src={icons.firefox.src} alt="" width={26} height={26} />
            <Bar w="44%" h={34} r={17} tone={2} />
            <div>
              {[0, 1, 2, 3].map((tile) => (
                <Bar key={tile} w={72} h={54} r={10} tone={1} />
              ))}
            </div>
          </div>
        )}
      </Window>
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
          <Browser app={scene.app} />
          <Launcher {...scene} />
        </div>
      )}
    </Stage>
  );
}
