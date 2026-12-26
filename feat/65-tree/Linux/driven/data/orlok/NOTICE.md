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
| MET Norway forecasts | CC BY 4.0 | Weather widget |

Tinycast's AI provider marks are third-party trademarks and are not copied.

## Unicode

`core/fold_table.blood` is made from the Unicode Character Database, version 15.1. Copyright © 1991-2023
Unicode, Inc. The names of currencies in `calc/money_table.blood` and of countries in `calc/place_names.blood` are
from the Unicode Common Locale Data Repository, by way of Tinycast. Used under the [Unicode License](https://www.unicode.org/license.txt).

`scripts/make-emoji-table.py` makes `core/emoji_table.blood` from two of Unicode's works: the list of emoji, `emoji-test.txt`
of Unicode Emoji, and the English names and keywords of the Unicode Common Locale Data Repository, release 48. Both are
under this license:

```text
UNICODE LICENSE V3

COPYRIGHT AND PERMISSION NOTICE

Copyright © 2004-2025 Unicode, Inc.

NOTICE TO USER: Carefully read the following legal agreement. BY
DOWNLOADING, INSTALLING, COPYING OR OTHERWISE USING DATA FILES, AND/OR
SOFTWARE, YOU UNEQUIVOCALLY ACCEPT, AND AGREE TO BE BOUND BY, ALL OF THE
TERMS AND CONDITIONS OF THIS AGREEMENT. IF YOU DO NOT AGREE, DO NOT
DOWNLOAD, INSTALL, COPY, DISTRIBUTE OR USE THE DATA FILES OR SOFTWARE.

Permission is hereby granted, free of charge, to any person obtaining a
copy of data files and any associated documentation (the "Data Files") or
software and any associated documentation (the "Software") to deal in the
Data Files or Software without restriction, including without limitation
the rights to use, copy, modify, merge, publish, distribute, and/or sell
copies of the Data Files or Software, and to permit persons to whom the
Data Files or Software are furnished to do so, provided that either (a)
this copyright and permission notice appear with all copies of the Data
Files or Software, or (b) this copyright and permission notice appear in
associated Documentation.

THE DATA FILES AND SOFTWARE ARE PROVIDED "AS IS", WITHOUT WARRANTY OF ANY
KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT OF
THIRD PARTY RIGHTS.

IN NO EVENT SHALL THE COPYRIGHT HOLDER OR HOLDERS INCLUDED IN THIS NOTICE
BE LIABLE FOR ANY CLAIM, OR ANY SPECIAL INDIRECT OR CONSEQUENTIAL DAMAGES,
OR ANY DAMAGES WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS,
WHETHER IN AN ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION,
ARISING OUT OF OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THE DATA
FILES OR SOFTWARE.

Except as contained in this notice, the name of a copyright holder shall
not be used in advertising or otherwise to promote the sale, use or other
dealings in these Data Files or Software without prior written
authorization of the copyright holder.

SPDX-License-Identifier: Unicode-3.0
```

## Blood

The compiler, standard library and `ui` package come from
[anomalyco/blood](https://github.com/anomalyco/blood) under the MIT License.

## wgpu-native

The Linux package brings `libwgpu_native.so` from [gfx-rs/wgpu-native](https://github.com/gfx-rs/wgpu-native),
version 29.0.1.1, unchanged. Used under the Apache License 2.0, which is in `assets/licenses/Apache-2.0.txt`.

## Pi and Node.js

When somebody turns AI on and chooses Set Up, Orlok downloads two works and runs them unchanged, in its own folder:

- [Pi](https://pi.dev/), the coding agent of [earendil-works/pi](https://github.com/earendil-works/pi), version
  1.12.0, from the npm registry, with the packages that `ai/pi/package-lock.json` lists. Pi is under the MIT License,
  and each of its packages under its own license, which npm puts beside it.
- [Node.js](https://nodejs.org/), version 24.24.0, the official build for that computer from nodejs.org. Node.js is
  under the MIT License, and the licenses of the works it carries are in the `LICENSE` file inside it.

Orlok does not bring either of them in its own download, and is not affiliated with or endorsed by either project.

The Orlok icon in `assets/icon/` was drawn for this project. It uses nothing of Tinycast's.
