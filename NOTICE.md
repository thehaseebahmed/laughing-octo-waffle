# Notices

Orlok\
Copyright (C) 2026 Haseeb Ahmed

Orlok is free software: you can redistribute it and/or modify it under the terms of the GNU Affero
General Public License as published by the Free Software Foundation, either version 3 of the License, or
(at your option) any later version. It comes with no warranty. The full terms are in [LICENSE](LICENSE).

## Tinycast

Tinycast\
Copyright (C) 2026 Abue Ammar

Orlok is a derivative work of Tinycast, <https://github.com/abue-ammar/tinycast>, which is licensed
under the GNU Affero General Public License, version 3 or any later version.

The port follows Tinycast at commit `d86200bc53eb5a7a34c52b66bd664e31023f9579` (24 December 2026). Its
specs, invariants, geometry and test cases are the source for this project's. The code is rewritten in
Blood, and files that follow a Tinycast source file say so on their first line.

Tinycast's name, icon and brand art belong to its author. Orlok does not use them and is not
affiliated with or endorsed by Tinycast.

## Carried by Tinycast, added here when the feature lands

Tinycast's own NOTICE records third-party work. Each notice below moves here in full, in the pull
request that ports the code it covers:

| Work | License | Arrives with |
|---|---|---|
| Rooms, by Sara Gordić | MIT | Window rooms |
| fsearch, by Noah Dunnagan | MIT | File search |
| Unicode CLDR keywords | Unicode License | Emoji |
| MET Norway forecasts | CC BY 4.0 | Weather widget |

Tinycast's AI provider marks are third-party trademarks and are not copied.

## Unicode

`core/fold_table.blood` is made from the Unicode Character Database, version 15.1. Copyright © 1991-2023
Unicode, Inc. The names of currencies in `calc/money_table.blood` and of countries in `calc/place_names.blood` are
from the Unicode Common Locale Data Repository, by way of Tinycast. Used under the [Unicode License](https://www.unicode.org/license.txt).

## Blood

The compiler, standard library and `ui` package come from
[anomalyco/blood](https://github.com/anomalyco/blood) under the MIT License.

## wgpu-native

The Linux package brings `libwgpu_native.so` from [gfx-rs/wgpu-native](https://github.com/gfx-rs/wgpu-native),
version 29.0.1.1, unchanged. Used under the Apache License 2.0, which is in `assets/licenses/Apache-2.0.txt`.

The Orlok icon in `assets/icon/` was drawn for this project. It uses nothing of Tinycast's.
