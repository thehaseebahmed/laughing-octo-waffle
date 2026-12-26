# Orlok's website

One static page, built with [Astro](https://astro.build).

```sh
npm install
npm run dev      # http://localhost:4321
npm run check    # types and formatting
npm run build    # writes dist/
npm test         # drives dist/ in a browser, at five sizes
```

`npm test` needs a browser once: `npx playwright install chromium`.

## The demos

The page has no screenshots. Its pictures of the launcher are drawn, in `src/demo/`, and may show only what
the app does. `src/stageshow/` holds the parts they use from
[Stageshow](https://github.com/benjitaylor/skills) (MIT), copied as they are.

## Keep it true

- `src/data/progress.ts` says what works where, and since when. Change it when a pull request of the port
  passes its checks on a system.
- `src/data/keys.ts` lists the keys.
- `src/data/install.ts` has the lines that install Orlok. A test compares them with `docs/install.md`.

## Where it lives

At https://orlok.thehaseebahmed.com, on GitHub Pages. A push to `main` that changes `website/` builds it, tests it and puts
it online. A pull request only builds and tests.

The repository's Pages settings hold the domain, and need Source set to "GitHub Actions". With "Deploy from a
branch", GitHub tries to build the whole repository as a Jekyll site and fails.

`SITE_URL` in `.github/workflows/website.yml` is the address for the canonical link and the social card. A host
that serves the site from a folder also needs `BASE_PATH=/that-folder`.

## Sounds

[Tonette](https://tonette.maybepratik.com) makes them in `src/scripts/page.ts`. The system tabs sound by
themselves; the big key and the keyboard picker name theirs in `index.astro`. The demo is silent, as it runs
on its own. The header has the on/off switch. In development, Tonette's panel tunes the sounds.
