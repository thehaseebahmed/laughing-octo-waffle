// Lists the launcher shots that the page still waits for.
import { readdirSync } from "node:fs";
import { shots, type Shot } from "../src/data/shots.ts";

const files = readdirSync(new URL("../src/assets/shots/", import.meta.url));
const empty = (Object.entries(shots) as [string, Shot][]).filter(
  ([id]) => !files.some((file) => file.startsWith(`${id}.`)),
);

for (const [id, shot] of empty) console.log(`${id}\n  ${shot.capture}\n  ${shot.size}\n`);
console.log(`${empty.length} of ${Object.keys(shots).length} slots are empty.`);
