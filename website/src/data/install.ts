/** The lines people paste, as docs/install.md has them. The website serves both scripts from its own root. */
export const installs = [
  {
    id: "mac",
    name: "macOS",
    where: "In Terminal, on a Mac with Apple silicon and macOS 15 or later",
    line: "curl -fsSL https://orlok.dev/install.sh | sh",
  },
  {
    id: "windows",
    name: "Windows",
    where: "In PowerShell, on 64-bit Windows",
    line: "irm https://orlok.dev/install.ps1 | iex",
  },
  {
    id: "linux",
    name: "Linux",
    where: "In a terminal, on a 64-bit PC with Ubuntu 24.04, Debian 13 or newer",
    line: "wget -qO- https://orlok.dev/install.sh | sh",
  },
] as const;
