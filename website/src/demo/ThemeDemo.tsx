/** Switch Theme, run from the launcher: dark, then paper. */
import { Search } from "lucide-react";
import { Stage } from "../stageshow/stage";
import type { Act } from "../stageshow/act";
import { Head, Row } from "./parts";

type Scene = { light: boolean };
const dark: Scene = { light: false };

async function script(a: Act<Scene>) {
  await a.wait(2200);
  await a.key("enter");
  await a.set({ light: true });
  await a.wait(2600);
  await a.key("enter");
  await a.set({ light: false });
  await a.wait(600);
}

export default function ThemeDemo() {
  return (
    <Stage
      width={500}
      height={317}
      initial={dark}
      poster={dark}
      script={script}
      theme="dark"
      keys="bottom-right"
      fill
    >
      {({ light }) => (
        <div className="od-desktop">
          <div className="od-panel" data-paper={light || undefined}>
            <div className="od-search">
              <Search size={18} />
              <span className="od-query">theme</span>
              <span className="od-caret" />
            </div>
            <Head>Results</Head>
            <Row icon="command" name="Switch Theme" kind="Command" selected />
            <Head>Use “theme” with…</Head>
            <Row icon="link" name="Google" kind="Quicklink" />
            <Row icon="link" name="Wikipedia" kind="Quicklink" />
            <Row icon="link" name="YouTube" kind="Quicklink" />
          </div>
        </div>
      )}
    </Stage>
  );
}
