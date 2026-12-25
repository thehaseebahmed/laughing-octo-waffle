/** A small seeded random, so a torn edge looks the same in every build. */
function random(seed: number) {
  let s = seed * 2654435761;
  return () => {
    s = (s + 0x6d2b79f5) | 0;
    let t = Math.imul(s ^ (s >>> 15), 1 | s);
    t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t;
    return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
  };
}

type Side = "top" | "right" | "bottom" | "left";

interface Tear {
  seed: number;
  /** How deep the tear bites, in px, on each side. A side left out stays straight. */
  depth: Partial<Record<Side, number>>;
  /** Points along each side. */
  steps?: Partial<Record<Side, number>>;
}

/** A clip-path polygon with torn sides. It is worked out at build time and costs the browser nothing. */
export function torn({ seed, depth, steps = {} }: Tear): string {
  const next = random(seed);
  const points: string[] = [];
  const bite = (side: Side) => ((depth[side] ?? 0) * next()).toFixed(1);
  const walk = (side: Side, at: (along: string, deep: string) => string) => {
    const count = depth[side] ? (steps[side] ?? 8) : 1;
    let along = 0;
    for (let i = 0; i < count; i++) {
      points.push(at(along.toFixed(2), bite(side)));
      along = (100 * (i + 0.35 + next() * 0.65)) / count;
    }
  };
  walk("top", (along, deep) => `${along}% ${deep}px`);
  walk("right", (along, deep) => `calc(100% - ${deep}px) ${along}%`);
  walk("bottom", (along, deep) => `calc(100% - ${along}%) calc(100% - ${deep}px)`);
  walk("left", (along, deep) => `${deep}px calc(100% - ${along}%)`);
  return `polygon(${points.join(",")})`;
}
