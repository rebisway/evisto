# Instrumentation et données

Des instruments pour suivre des canaux, et des tableaux qui se résument sans écrire de code.

## Carte d'alarmes

Une tuile par canal listé. Avec les seuils d'avertissement et d'alarme, la tuile est verte, orange ou rouge ; sans seuil, elle est rouge quand la valeur diffère de 0. Un canal sans valeur affiche `?`.

## Horizon artificiel

Choisissez un canal pour l'assiette et un pour le roulis, en degrés.

## Équation

Le champ **Formule** reprend l'écriture de LaTeX.

```
x = \frac{-b \pm \sqrt{b^2 - 4ac}}{2a}
```

| Écriture | Résultat |
|---|---|
| `\frac{a}{b}` | fraction |
| `\sqrt{x}` | racine |
| `x^2`, `a_n` | exposant, indice |
| `\alpha`, `\pi`, `\Omega` | lettres grecques |
| `\sum`, `\int`, `\infty`, `\le`, `\pm`, `\to` | signes |

## Calendrier

Le mois en cours, le jour entouré. Ajoutez un jour marqué par ligne, au format `2026-12-31 Texte`.

## Résumer un tableau

Le champ **Résumé** d'un widget Données regroupe les lignes retenues par le filtre.

```
by region: sum sales, mean sales, count
```

donne une ligne par région. Les opérations sont `sum`, `mean`, `min`, `max` et `count`.

```
pivot region, year: sum sales
```

croise les deux colonnes : une ligne par région, une colonne par année. Le résultat se dessine comme tout tableau, en barres ou en courbes.
