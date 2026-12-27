# Licences des composants tiers

Le code de ce dépôt est sous licence MIT (voir LICENSE). Les composants ci-dessous gardent la leur.

| Composant | Où | Licence |
|---|---|---|
| stb_image, stb_image_write, stb_truetype, stb_rect_pack, stb_vorbis (Sean Barrett et contributeurs) | `src/third_party/stb` | MIT ou domaine public, texte à la fin de chaque fichier |
| Share Tech Mono (Carrois Type Design, Ralph du Carrois) | `donnees/police.ttf` | SIL Open Font License 1.1, texte dans `donnees/OFL.txt` |
| En-têtes de décodage Vorbis, repris des tables de vgmstream | `donnees/vorbis-setup.bin` | licence de vgmstream, ci-dessous |

Le programme est lié à ces bibliothèques, fournies par le VitaSDK :

| Bibliothèque | Licence |
|---|---|
| [vitaGL](https://github.com/Rinnegatamante/vitaGL), [vitaShaRK](https://github.com/Rinnegatamante/vitaShaRK) | LGPL 3.0 |
| [SceShaccCgExt](https://github.com/bythos14/SceShaccCgExt) | LGPL 2.1 |
| [pthread-embedded](https://github.com/vitasdk/pthread-embedded) | LGPL 2.1 |
| [SDL2](https://www.libsdl.org) | zlib |
| [taiHEN](https://github.com/yifanlu/taiHEN) (interface), math-neon | MIT |

Le texte de ces licences est dans le dossier [`licences`](https://github.com/codingt0m/reigns-vita/tree/main/licences) : LGPL 3.0 (avec la GPL 3.0 qu'elle complète) et LGPL 2.1.

Le code source complet et les instructions de construction de ce dépôt permettent de relier le programme à une version modifiée de ces bibliothèques.

## vgmstream

```
Copyright (c) 2008-2025 Adam Gashlin, Fastelbja, Ronny Elfert, bnnm,
                        Christopher Snowhill, NicknineTheEagle, bxaimc,
                        Thealexbarney, CyberBotX, EdnessP, et al

Portions Copyright (c) 2004-2008, Marko Kreen
Portions Copyright 2001-2007  jagarl / Kazunori Ueno <jagarl@creator.club.ne.jp>
Portions Copyright (c) 1998, Justin Frankel/Nullsoft Inc.
Portions Copyright (C) 2006 Nullsoft, Inc.
Portions Copyright (c) 2005-2007 Paul Hsieh
Portions Copyright (C) 2000-2004 Leshade Entis, Entis-soft.
Portions Public Domain originating with Sun Microsystems

Permission to use, copy, modify, and distribute this software for any
purpose with or without fee is hereby granted, provided that the above
copyright notice and this permission notice appear in all copies.

THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES
WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF
MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR
ANY SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN
ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF
OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.
```
