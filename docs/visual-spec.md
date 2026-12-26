# Visual spec

**Geometry, states and keyboard flow come from Tinycast. Colour, type and texture come from
blood-lang.org.** When the two disagree, Tinycast wins on where a thing is and how it behaves, and
blood-lang.org wins on what it looks like.

Sources: Tinycast's `docs/ui.md`, `DesignSystem/Theme.swift` and `docs/screenshot.jpg`; the live site and
its source in Blood's `site/`, both read on 25 December 2026.

## Kept from Tinycast, number for number

| Part | Value |
|---|---|
| Panel | 750 × 475, corner 26 |
| Compact bar | 56 high, a full capsule |
| Header | 36 high, padding 10; search icon lines up with row icons, query with row titles |
| Bottom bar | 52 high, floats over the list |
| Row | 26 icon slot, gap 10, insets 8 across and 6 down, corner 10 |
| Answer card | 110 high, corner 10, two equal halves around an arrow, text 22 shrinking to 13 before it is cut |
| Copied picture | the small copy, fitted in the row's 26 tile and in the preview up to 260 high, corner 10, a `line` hairline |
| Colour swatch | 220 × 130 in the preview, 108 × 64 on the card, corner 10, a `line` hairline; squares of 5 in `line` under one that lets light through |
| Keycap | 18 square, corner 6, gap 2 |
| Menu button | 36 circle |
| Action menu | 320 wide, corner 16, rows 36 high with corner 10, inset 8 from the panel edge |
| Dialog | 420 wide, corner 20, buttons 34 high |
| Spacing scale | 2, 4, 6, 8, 10, 12, 18, 20 |
| Emoji cell | 56 high, corner 12, 10 apart, 6 to 10 in a row that fill the width. The grid is 16 from the edge, its sections 14 apart |
| Edge fade | rows dissolve under both bars: 78 at the top, 80 at the bottom |

States, in order: selected beats hovered beats plain. Hover arms only when the pointer moves, never
because a row slid under it. Selection scrolls only for keyboard moves.

## Colour, dark

The site is near-black with warm greys and one red. `ground` and `slabHover` are sampled from the live
page (`slabHover` is its code block); `slab` is one step lighter so a selected row stands out.

| Token | Value | Used for | Tinycast's |
|---|---|---|---|
| `ground` | `#0D0D0D` at 98% | the panel | black 40% over blur |
| `slab` | `#211E1B` | selected row, footer controls | white 10% |
| `slabHover` | `#161513` | hovered row, menus | white 5% |
| `line` | `#343230` | keycap borders, preview hairline | white 20%, 10% |
| `ink` | `#F6F6F6` | titles, query | white |
| `inkDim` | `#A3A3A3` | section headers, kind labels | white 60% |
| `inkFaint` | `#8C8982` | placeholder | white 40% |
| `blood` | `#DC1F3A` | the marker, the caret | none |
| `bloodInk` | `#0A0A0A` | text on `blood` | none |
| `bloodText` | `#FF4258` | red text on the ground, errors | system red |

Red is spent in one place at a time: the thing Return will act on. Text on `blood` is bold, because
near-black on this red is 4.0:1, enough for bold or large text only. When a menu is open the marker is in
the menu, and the row it is about keeps only its fill.

## Colour, light

The site has no light version, so this one is ours: the same roles on warm paper.

| Token | Value |
|---|---|
| `ground` | `#EDECE7` at 98% |
| `slab` | `#DAD8D1` |
| `slabHover` | `#E4E2DC` |
| `line` | `#B9B6AE` |
| `ink` | `#0A0A0A` |
| `inkDim` | `#55524D` |
| `inkFaint` | `#66635D` |
| `blood`, `bloodInk` | `#DC1F3A`, `#FFFFFF` |
| `bloodText` | `#B10D24` |

## Type

The site sets everything in a monospaced face, labels in capitals, and prose in lower case. Its own fonts
are not in Blood's repository and carry no license we can use, so the port ships an open-licensed
monospace instead: JetBrains Mono (SIL Open Font License).

| Role | Size | Style |
|---|---|---|
| Query | 20 | regular |
| Row title | 13 | regular; bold when selected |
| Section header | 11 | capitals |
| Kind label | 11 | regular |
| Keycap, footer | 12 | medium |

A monospace runs about a fifth wider than Tinycast's system font. Titles truncate with an ellipsis before
the kind label, never the other way round.

## Texture

- **The marker.** The site's signature is a torn-edged red block behind bold, near-black capitals. In the
  launcher it sits behind the title Return acts on: the selected row's, the
  calculator's answer, or the open menu's.
- **Torn edges** are drawn as one line per point of height, each a little longer or shorter than the
  last. Triangles would look rough, because Blood's Linux renderer does not smooth them.
- **Fading rows.** Blood mixes colours as light and macOS mixes them as numbers, so the fade is
  corrected to look like Tinycast's in both themes.
- **Grain.** The site's ground carries a very faint noise. Not drawn yet.
- **Hatching.** Progress bars use the site's diagonal hatch.
- **Glass** becomes slab. Tinycast's floating glass controls keep their shape and place, in flat
  `slab` with a `line` border.

## Other styles

`appearance.style` in the settings picks one of four: `orlok`, which is everything above, `glass`, `fluent` or `material`. Each has a
light and a dark side, and `appearance.theme` picks that as before. A style changes colours (`view/colors.blood`), corners, type and the
way a selected row looks (`view/skin.blood`). Where things are, the sizes of rows and bars, and every key stay Tinycast's.

Read on 25 December 2026. Where a number is ours and not theirs, the table says so.

| | Glass | Fluent | Material |
|---|---|---|---|
| Follows | [Materials](https://developer.apple.com/design/human-interface-guidelines/materials), [Color](https://developer.apple.com/design/human-interface-guidelines/color) and [Adopting Liquid Glass](https://developer.apple.com/documentation/TechnologyOverviews/adopting-liquid-glass) | [Geometry](https://learn.microsoft.com/en-us/windows/apps/design/signature-experiences/geometry), [Typography](https://learn.microsoft.com/en-us/windows/apps/design/signature-experiences/typography), [Acrylic](https://learn.microsoft.com/en-us/windows/apps/design/style/acrylic), and the colours in Microsoft's package `@fluentui/tokens` 1.0.0-alpha.25 | the baseline tokens in Google's package `@material/web` 2.5.0 |
| Ground | system grey 6 | `colorNeutralBackground2`; `#1F1F1F`, `#FAFAFA` | `surface-container-low` |
| Selected row | blue, white words | neutral grey 22 and 92, and a line of 3 × 16 in the brand colour (ours, after Windows' own lists) | `secondary-container` |
| Main button, switch | the same blue | `colorCompoundBrandBackground` | `primary` |
| Corners: panel, row, menu, question | 26, 18, 20, 26. A row is 8 inside the panel and shares its centre (ours, from their rule) | 8, 4, 8, 8 | 28, 16, 16, 28 |
| Titles, small print | 13, 11 (Tinycast's) | 14, 12, semibold for emphasis | 14, 12 |
| Under a question | black, 35% and 50% (ours) | black, 40% and 50% | black, 32% (ours) |

- **What is behind.** On a Mac, Glass lies on `NSGlassEffectView`, or on a blur before macOS 26, and the ground is 75% solid (ours). On
  Windows 11, Fluent lies on acrylic in the same way. Everywhere else both are solid: no blur is there on every Linux desktop.
  Fluent's dark side is lighter over acrylic: its ground is `#2C2C2C`, Microsoft's grey for where acrylic cannot be. On the light
  side a selected row is grey 88 there.
- **Blue for Glass** is Apple's blue for increased contrast, `#1E6EF4`, because small white words are read on it. The blue and red words
  on a light ground are a little darker than Apple's, to meet 4.5:1.
- **Type** is the system's own face: San Francisco, Segoe UI, or what the Linux desktop uses. Those of Apple and Microsoft may not be
  shipped with an app, so Glass on Windows is in Segoe UI. Material is in the system's face too, and not in Roboto.
- **Headings** are not in capitals. Apple and Microsoft both ask for that.
- **Not taken over:** bending light in the glass where the system does not do it, Material's ripple, and the system's accent colour.

## Settings window

| Part | Value |
|---|---|
| Window | 900 × 700, at least 760 × 440, with the system's own frame |
| Sidebar | 232 wide, tabs 34 high with corner 10, a hairline to the pane; 28 lower on a Mac, under the window buttons |
| Card | corner 10, inset 20, `slab_hover` with a `line` border and hairlines between rows |
| Row | 44 high, 56 with a note, 40 in a list of apps |
| Switch | 36 × 20, red and right when on, hollow and left when off |
| Choices | all in sight in one frame of 24, the picked one bold on `line` |
| Tick | 18 square, without red: a list has too many of them |

Tinycast draws this window with macOS's own controls. Blood has none, so they are drawn here, the same on all three
systems. Its popup menus became choices that are all in sight.

## Accessibility

In every style, every text colour meets 4.5:1 on its ground, except bold text on `blood` in dark, which meets 3:1.
Selection never relies on red alone: the row also has its fill and its bold title. "Reduce motion"
turns off movement but not state changes.
