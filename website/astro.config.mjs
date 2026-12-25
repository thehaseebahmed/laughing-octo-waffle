import react from "@astrojs/react";
import { defineConfig } from "astro/config";
import { tonette } from "tonette/vite";

// The workflow that puts the site online sets both. Without them it builds for the root of any host.
// SITE_URL adds the canonical and social-card addresses. BASE_PATH is for a host that serves it from a folder.
const { SITE_URL, BASE_PATH } = process.env;

export default defineConfig({
  ...(SITE_URL && { site: SITE_URL }),
  ...(BASE_PATH && { base: BASE_PATH }),
  integrations: [react()],
  // In development only: lets the Tonette panel save its changes into the code.
  vite: { plugins: [tonette()] },
  build: { inlineStylesheets: "always" },
  devToolbar: { enabled: false },
});
