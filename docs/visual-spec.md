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

Every text colour meets 4.5:1 on its ground, except bold text on `blood` in dark, which meets 3:1.
Selection never relies on red alone: the row also has its fill and its bold title. "Reduce motion"
turns off movement but not state changes.
