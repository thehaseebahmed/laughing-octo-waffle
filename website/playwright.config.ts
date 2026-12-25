import { defineConfig, devices } from "@playwright/test";

// The same folder the build was made for, so the tests see the addresses that visitors will.
const url = `http://localhost:4321${process.env["BASE_PATH"] ?? ""}/`;
const at = (width: number, height: number) => ({
  ...devices["Desktop Chrome"],
  viewport: { width, height },
});

export default defineConfig({
  testDir: "tests",
  fullyParallel: true,
  forbidOnly: !!process.env["CI"],
  reporter: "list",
  use: { baseURL: url },
  webServer: { command: "npm run preview", url, reuseExistingServer: !process.env["CI"] },
  projects: [
    { name: "phone", use: { ...devices["Pixel 7"], viewport: { width: 390, height: 844 } } },
    { name: "small-phone", use: { ...devices["Pixel 7"], viewport: { width: 340, height: 640 } } },
    { name: "tablet", use: at(820, 1180) },
    { name: "desktop", use: at(1440, 900) },
    { name: "wide", use: at(1920, 1080) },
  ],
});
