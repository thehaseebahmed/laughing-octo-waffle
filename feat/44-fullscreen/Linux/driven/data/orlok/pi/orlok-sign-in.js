// Orlok's own Pi extension, loaded with `-e` into a Pi that runs in RPC mode only while Orlok's sign-in screen needs
// it. It adds three commands that sign in to a provider's account with Pi's own login flows (ModelRuntime.login), so
// that Pi keeps the credential in its auth.json as `pi auth login` would. Each step of a flow reaches Orlok as an
// extension UI notification whose message is JSON: {"orlok": {...}}. Questions are asked with Pi's own dialogs.

import { getAgentDir, ModelRuntime, SettingsManager } from "@earendil-works/pi-coding-agent";

const say = (ctx, o) => ctx.ui.notify(JSON.stringify({ orlok: o }), "info");

/** The providers with an account sign-in, as Pi keeps them. */
async function list(ctx, runtime) {
  const all = await runtime.listCredentials();
  say(ctx, { type: "list", providers: all.filter((c) => c.type === "oauth").map((c) => c.providerId) });
}

/** One question of a flow, asked as Pi's dialog. A secret is said so first, so that Orlok hides what is typed. */
async function ask(ctx, p) {
  const opts = p.signal ? { signal: p.signal } : undefined;
  if (p.type === "select") {
    const labels = p.options.map((o) => o.label);
    const picked = await ctx.ui.select(p.message, labels, opts);
    const o = p.options.find((x) => x.label === picked);
    if (!o) throw new Error("cancelled");
    return o.id;
  }
  if (p.type === "secret") say(ctx, { type: "secret" });
  const v = await ctx.ui.input(p.message, p.placeholder, opts);
  if (v === undefined) throw new Error("cancelled");
  return v;
}

async function withRuntime(ctx, provider, work) {
  const runtime = await ModelRuntime.create();
  try {
    await work(runtime);
  } catch (err) {
    say(ctx, { type: "failed", provider, message: String((err && err.message) || err) });
  } finally {
    await runtime.dispose();
  }
}

export default function (pi) {
  pi.registerCommand("orlok-sign-ins", {
    description: "Lists the providers with an account sign-in, for Orlok",
    handler: async (_args, ctx) => withRuntime(ctx, "", (runtime) => list(ctx, runtime)),
  });
  pi.registerCommand("orlok-sign-in", {
    description: "Signs in to a provider's account, for Orlok",
    handler: async (args, ctx) => {
      const provider = (args || "").trim();
      await withRuntime(ctx, provider, async (runtime) => {
        const device = () => SettingsManager.create(process.cwd(), getAgentDir()).getOrCreateDeviceId();
        await runtime.login(provider, "oauth", { prompt: (p) => ask(ctx, p), notify: (e) => say(ctx, e) }, { getDeviceId: device });
        say(ctx, { type: "done", provider });
        await list(ctx, runtime);
      });
    },
  });
  pi.registerCommand("orlok-sign-out", {
    description: "Signs out of a provider's account, for Orlok",
    handler: async (args, ctx) => {
      const provider = (args || "").trim();
      await withRuntime(ctx, provider, async (runtime) => {
        await runtime.logout(provider);
        say(ctx, { type: "signed_out", provider });
        await list(ctx, runtime);
      });
    },
  });
}
