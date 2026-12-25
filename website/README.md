# Orlok's website

One static page, built with [Astro](https://astro.build).

```sh
npm install
npm run dev      # http://localhost:4321
npm run check    # types and formatting
npm run build    # writes dist/
npm test         # drives dist/ in a browser, at five sizes
npm run shots    # lists the launcher shots still missing
```

`npm test` needs a browser once: `npx playwright install chromium`.

## Add a launcher shot

1. `npm run shots` lists each empty slot, what to capture and at which size.
2. Save the file as `src/assets/shots/<slot>.png`. A jpg, webp, avif, mp4 or webm works too.
3. That is all. The slot shows it, and the build makes the smaller and lighter copies of a picture.

For a video, a picture with the same name is its first frame. Its alternative text and caption are in
`src/data/shots.ts`. Capture on a 2x display. The pictures there now came from CI, at 1x.

Only the real app goes in a slot. Never a drawing of it.

## The demo at the top

`src/demo/LauncherDemo.tsx` is the one drawing on the page, and its caption says so. It may show only what
works today. `src/stageshow/` holds the parts it uses from [Stageshow](https://github.com/benjitaylor/skills)
(MIT), copied as they are.

## Keep it true

- `src/data/progress.ts` says what works where, and since when. Change it when a pull request of the port
  passes its checks on a system.
- `src/data/keys.ts` lists the keys.

## Where it lives

At https://orlok.dev, on GitHub Pages. A push to `main` that changes `website/` builds it, tests it and puts
it online. A pull request only builds and tests.

The repository's Pages settings hold the domain, and need Source set to "GitHub Actions". With "Deploy from a
branch", GitHub tries to build the whole repository as a Jekyll site and fails.

`SITE_URL` in `.github/workflows/website.yml` is the address for the canonical link and the social card. A host
that serves the site from a folder also needs `BASE_PATH=/that-folder`.

## Sounds

[Tonette](https://tonette.maybepratik.com) makes them in `src/scripts/page.ts`. The system tabs sound by
themselves; the big key and the keyboard picker name theirs in `index.astro`. The demo is silent, as it runs
on its own. The footer has the switch and the volume. In development, Tonette's panel tunes the sounds.
