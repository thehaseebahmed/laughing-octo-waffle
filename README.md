# Orlok

A keyboard launcher for macOS, Linux and Windows, written in [Blood](https://blood-lang.org).

Orlok is a port of [Tinycast](https://github.com/abue-ammar/tinycast) by Abue Ammar, a macOS launcher
written in Swift. It keeps Tinycast's layout, spacing, states and keyboard flow. Its colours, type and
texture take after blood-lang.org.

**Status: it finds and opens your apps.** Run it, type part of a name, press Return. It has no global
shortcut yet, so it starts, opens one thing and ends. `orlok apps` prints what it finds, and `orlok demo`
opens it on made-up entries. Features arrive one pull request at a time, in the order of the
[plan](docs/plan.md).

- [Plan and order of work](docs/plan.md)
- [Feature matrix, per system](docs/features.md)
- [Architecture](docs/architecture.md)
- [Visual spec](docs/visual-spec.md)
- [What the feasibility test found](docs/feasibility.md)
- [Working on it](docs/development.md)

## License

[AGPL-3.0](LICENSE), because Tinycast is AGPL-3.0 and this is a derivative work. See
[NOTICE.md](NOTICE.md) for attribution.
