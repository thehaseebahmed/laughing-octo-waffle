/**
 * The pieces of the drawn launcher that the demos share. They copy the app's own look (docs/visual-spec.md)
 * and may show only what the app does.
 */
import { AlignLeft, CornerDownLeft, Infinity as Loop, Mail, Menu, Power, SquareTerminal } from "lucide-react";
import type { ReactNode } from "react";
import { torn } from "../lib/torn";
import chrome from "../assets/demo/chrome.png";
import cmake from "../assets/demo/cmake.png";
import edge from "../assets/demo/edge.png";
import firefox from "../assets/demo/firefox.png";
import htop from "../assets/demo/htop.png";
import orlok from "../assets/demo/orlok.png";
import "./demo.css";

export const icons = { chrome, cmake, edge, firefox, htop, orlok };

const tear = torn({ seed: 5, depth: { left: 3, right: 3 }, steps: { left: 6, right: 6 } });

/** Words with the red marker behind them when they are what Return acts on. */
export function Name({ on, children }: { on: boolean; children: ReactNode }) {
  return (
    <span className="od-name" data-on={on || undefined}>
      {on && <span className="od-marker" style={{ clipPath: tear }} />}
      <span>{children}</span>
    </span>
  );
}

const glyphs = {
  command: SquareTerminal,
  link: Loop,
  system: Power,
  mail: Mail,
  text: AlignLeft,
};
export type Icon = keyof typeof glyphs | keyof typeof icons;

export function Glyph({ icon }: { icon: Icon }) {
  if (icon in icons) return <img src={icons[icon as keyof typeof icons].src} alt="" width={26} height={26} />;
  const Drawn = glyphs[icon as keyof typeof glyphs];
  return (
    <span className="od-glyph">
      <Drawn size={15} />
    </span>
  );
}

export function Row(props: {
  icon: Icon;
  name: string;
  kind?: string;
  selected?: boolean;
  marked?: boolean;
}) {
  const { icon, name, kind, selected = false, marked = selected } = props;
  return (
    <div className="od-row" data-selected={selected || undefined}>
      <Glyph icon={icon} />
      <Name on={marked}>{name}</Name>
      {kind && <span className="od-kind">{kind}</span>}
    </div>
  );
}

export function Head({ children }: { children: ReactNode }) {
  return <div className="od-head">{children}</div>;
}

export function Keys({ caps }: { caps: string[] }) {
  return (
    <span className="od-caps">
      {caps.map((cap) => (
        <kbd key={cap}>{cap}</kbd>
      ))}
    </span>
  );
}

export function Footer({ action }: { action: string }) {
  return (
    <>
      <span className="od-menu">
        <Menu size={16} />
      </span>
      <div className="od-footer">
        <b>{action}</b>
        <kbd>
          <CornerDownLeft size={12} />
        </kbd>
        <span>Actions</span>
        <Keys caps={["⌘", "K"]} />
      </div>
    </>
  );
}
