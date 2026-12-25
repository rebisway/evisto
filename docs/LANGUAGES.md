# Languages of the interface / Langues de l'interface

| Code | Language |
|---|---|
| `de-de` | Deutsch |
| `en-us` | English |
| `es-es` | Español |
| `fr-fr` | Français |
| `it-it` | Italiano |
| `nl-nl` | Nederlands |
| `pt-br` | Português (Brasil) |

The language is chosen at the first start and in **Preferences > Language**. *Language of the system* follows Windows; a language without its own file takes another country of the same language (`fr-ca` → `fr-fr`), else English.

## Add a language

1. Copy `lang/en-us.txt` to `lang/<language>-<country>.txt`, in lower case (`pl-pl.txt`).
2. Change the first line, `@lang=English`, into the name of the language in that language (`@lang=Polski`): it is shown in the list of languages.
3. Translate the text after each `=`, never the key before it. Keep:
   - the `%s` and `%d`, in the same order: they receive a name, a number, a path;
   - `\n`, a line break;
   - the names of code (`draw(ui)`, `ui.time()`, `align="left"`) and of keys (`Ctrl+E`).
4. Save in UTF-8, without BOM. The fonts cover the Latin alphabets (up to U+017F) and typographic punctuation; other scripts need another font.
5. Copy the file into `lang/` beside `evisto.exe` and choose the language in the preferences: no build is needed.

A key missing from a file is shown as its name: compare the keys with `en-us.txt` after each new version of Evisto.

## Ajouter une langue

1. Copiez `lang/en-us.txt` en `lang/<langue>-<pays>.txt`, en minuscules (`pl-pl.txt`).
2. Changez la première ligne, `@lang=English`, en nom de la langue dans cette langue (`@lang=Polski`) : il figure dans la liste des langues.
3. Traduisez le texte après chaque `=`, jamais la clé qui le précède. Gardez :
   - les `%s` et `%d`, dans le même ordre : ils reçoivent un nom, un nombre, un chemin ;
   - `\n`, un retour à la ligne ;
   - les noms de code (`draw(ui)`, `ui.time()`, `align="left"`) et de touches (`Ctrl+E`).
4. Enregistrez en UTF-8, sans BOM. Les polices couvrent les alphabets latins (jusqu'à U+017F) et la ponctuation typographique ; d'autres écritures demandent une autre police.
5. Copiez le fichier dans `lang/` à côté de `evisto.exe` et choisissez la langue dans les préférences : aucune compilation n'est nécessaire.

Une clé absente d'un fichier s'affiche sous son nom : comparez les clés avec `en-us.txt` à chaque nouvelle version d'Evisto.
