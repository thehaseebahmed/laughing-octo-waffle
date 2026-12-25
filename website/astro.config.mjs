import { defineConfig } from "astro/config";

// The workflow that puts the site online sets both. Without them it builds for the root of any host.
// SITE_URL adds the canonical and social-card addresses. BASE_PATH is for a host that serves it from a folder.
const { SITE_URL, BASE_PATH } = process.env;

export default defineConfig({
  ...(SITE_URL && { site: SITE_URL }),
  ...(BASE_PATH && { base: BASE_PATH }),
  build: { inlineStylesheets: "always" },
  devToolbar: { enabled: false },
});
