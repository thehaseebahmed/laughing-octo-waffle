import AxeBuilder from "@axe-core/playwright";
import { expect, test } from "@playwright/test";
import { readFileSync } from "node:fs";
import { installs } from "../src/data/install.ts";

test.beforeEach(async ({ page }) => {
  await page.emulateMedia({ reducedMotion: "reduce" });
  await page.goto("./");
  await page.evaluate(() => document.fonts.ready);
});

test("nothing is wider than the screen", async ({ page }) => {
  const extra = await page.evaluate(() => {
    const wide = document.documentElement.clientWidth;
    return [...document.querySelectorAll("main *, header *, .foot *")]
      .filter((el) => !el.closest(".hand, .sr") && el.getBoundingClientRect().right > wide + 1)
      .map((el) => el.outerHTML.slice(0, 80));
  });
  expect(extra).toEqual([]);
});

test("buttons, tabs, keys and stamps stay on one line", async ({ page }) => {
  const wrapped = await page.evaluate(() =>
    [...document.querySelectorAll<HTMLElement>(".button, .link, .tabs button, .cap, .stamp, nav a")]
      .filter((el) => el.offsetParent)
      .filter((el) => {
        const words = document.createTreeWalker(el, NodeFilter.SHOW_TEXT, (node) =>
          node.parentElement?.closest(".sr") || !node.nodeValue?.trim() ? 2 : 1,
        );
        const lines: number[] = [];
        while (words.nextNode()) {
          const text = document.createRange();
          text.selectNodeContents(words.currentNode);
          lines.push(...[...text.getClientRects()].map((r) => r.top));
        }
        return Math.max(...lines) - Math.min(...lines) > 4;
      })
      .map((el) => el.textContent),
  );
  expect(wrapped).toEqual([]);
});

test("accessibility checks pass", async ({ page }) => {
  const { violations } = await new AxeBuilder({ page }).analyze();
  expect(violations.map(({ id, nodes }) => [id, nodes.map((n) => n.html.slice(0, 90))])).toEqual([]);
});

test("there are no screenshots, and every demo keeps its shape and says what it shows", async ({ page }) => {
  // The only pictures are the drawn demos' own small icons.
  expect(await page.locator("img:not(.demo-frame img)").count()).toBe(0);
  const demos = await page.locator(".demo-frame").all();
  expect(demos).toHaveLength(5);
  for (const demo of demos) {
    await expect(demo).toHaveAccessibleName(/\w/);
    const [wide, high] = await demo.evaluate((el) =>
      ["--wide", "--high"].map((side) => Number((el as HTMLElement).style.getPropertyValue(side))),
    );
    const box = await demo.boundingBox();
    expect(box!.width / box!.height).toBeCloseTo(wide! / high!, 1);
  }
});

test("the demo at the top is drawn", async ({ page }) => {
  await expect(page.locator("#stage .od-launcher")).toBeVisible();
  await expect(page.locator("#stage .od-name", { hasText: "Firefox" })).toBeVisible();
  // Its icons keep their own size, whatever the page's picture styles say.
  const icon = await page
    .locator("#stage .od-row[data-selected] img")
    .evaluate((img) => (img as HTMLElement).offsetWidth);
  expect(icon).toBe(26);
});

test("the key hides the stage and brings it back", async ({ page }) => {
  const key = page.getByRole("button", { name: "show or hide the launcher" });
  await expect(key).toHaveAttribute("aria-pressed", "true");
  await key.press("Space");
  await expect(key).toHaveAttribute("aria-pressed", "false");
  await expect(page.locator("#stage .demo")).toHaveCSS("opacity", "0");
  await key.click();
  await expect(page.locator("#stage .demo")).toHaveCSS("opacity", "1");
});

test("the header turns sound off and on, and remembers it", async ({ page }) => {
  await page.getByRole("button", { name: "Sound on" }).click();
  await page.reload();
  await page.getByRole("button", { name: "Sound off" }).click();
  await expect(page.getByRole("button", { name: "Sound on" })).toBeVisible();
});

test("the credit links open in a new window", async ({ page }) => {
  const links = page.locator("#origins a");
  await expect(links).toHaveCount(2);
  for (const link of await links.all()) await expect(link).toHaveAttribute("target", "_blank");
});

test("each system has its line to paste, and the button copies it", async ({ page, context }) => {
  await context.grantPermissions(["clipboard-read", "clipboard-write"]);
  for (const { name, line } of installs) {
    await page.getByRole("button", { name, exact: true }).click();
    await expect(page.locator("#get code:visible")).toHaveText([line]);
    await page.getByRole("button", { name: "Copy", exact: true }).click();
    await expect(page.getByRole("button", { name: "Copied" })).toBeVisible();
    expect(await page.evaluate(() => navigator.clipboard.readText())).toBe(line);
  }
});

test("the lines are the ones in the install guide", () => {
  const guide = readFileSync(new URL("../../docs/install.md", import.meta.url), "utf8");
  for (const { line } of installs) expect(guide).toContain(`\n${line}\n`);
});

test("a pressed key goes down on the page too", async ({ page }) => {
  await page.getByRole("button", { name: "Windows and Linux" }).click();
  const cap = page.locator("[data-code=KeyK]:visible");
  await page.keyboard.down("KeyK");
  await expect(cap).toHaveAttribute("data-down");
  await page.keyboard.up("KeyK");
  await expect(cap).not.toHaveAttribute("data-down");
});

test("every link inside the page leads somewhere", async ({ page }) => {
  const dead = await page.evaluate(() =>
    [...document.querySelectorAll<HTMLAnchorElement>("a")]
      .map((a) => a.getAttribute("href") ?? "")
      .filter((href) => !href.startsWith("https://") && !(href.length > 1 && document.querySelector(href))),
  );
  expect(dead).toEqual([]);
});

test("every file the page names is there", async ({ page, request }) => {
  const missing: string[] = [];
  const files = await page.evaluate(() =>
    [...document.querySelectorAll<HTMLElement>("link[href], img[src], source[srcset]")].flatMap((el) =>
      (el.getAttribute("srcset") ?? el.getAttribute("src") ?? el.getAttribute("href") ?? "")
        .split(", ")
        .map((part) => new URL(part.split(" ")[0]!, document.baseURI).href),
    ),
  );
  for (const file of files.filter((file) => file.startsWith("http://localhost")))
    if (!(await request.get(file)).ok()) missing.push(file);
  expect(files.length).toBeGreaterThan(5);
  expect(missing).toEqual([]);
});

test("without scripts, everything is still there", async ({ browser, baseURL }) => {
  const page = await (await browser.newContext({ javaScriptEnabled: false })).newPage();
  await page.goto(baseURL!);
  await expect(page.locator("[data-panel]:visible")).toHaveCount(3);
  await expect(page.locator(".caps:visible")).toHaveCount(14);
  await expect(page.locator("#get code:visible")).toHaveCount(3);
});

test("pictures", async ({ page }, { project }) => {
  // Bring the lazy pictures in before the full page is taken.
  for (const img of await page.locator("img:visible").all()) await img.scrollIntoViewIfNeeded();
  await page.waitForFunction(() => [...document.images].every((i) => !i.offsetParent || i.complete));
  await page.evaluate(() => scrollTo(0, 0));
  await page.screenshot({ path: `pictures/${project.name}-first.png` });
  await page.screenshot({ path: `pictures/${project.name}-page.png`, fullPage: true });
  await page.getByRole("button", { name: "show or hide the launcher" }).click();
  await page.locator("#stage").scrollIntoViewIfNeeded();
  await page.screenshot({ path: `pictures/${project.name}-hidden.png` });
  await page.getByRole("button", { name: "Mac", exact: true }).click();
  await page.keyboard.down("Alt");
  await page.keyboard.down("Space");
  await page.locator("#keys").screenshot({ path: `pictures/${project.name}-keys.png` });
});
