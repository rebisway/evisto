# Instrumentation and data

Instruments to follow channels, and tables summarized without writing code.

## Alarm map

One tile per listed channel. With warning and alarm limits, a tile is green, orange or red; without limits it is red when the value is not 0. A channel without a value shows `?`.

## Artificial horizon

Pick a channel for the pitch and one for the roll, in degrees.

## Equation

The **Formula** field takes LaTeX writing.

```
x = \frac{-b \pm \sqrt{b^2 - 4ac}}{2a}
```

| Writing | Result |
|---|---|
| `\frac{a}{b}` | fraction |
| `\sqrt{x}` | root |
| `x^2`, `a_n` | exponent, index |
| `\alpha`, `\pi`, `\Omega` | Greek letters |
| `\sum`, `\int`, `\infty`, `\le`, `\pm`, `\to` | signs |

## Calendar

The current month, today circled. Add one marked day per line, as `2026-12-31 Text`.

## Summarizing a table

The **Summary** field of a Data widget groups the rows kept by the filter.

```
by region: sum sales, mean sales, count
```

gives one row per region. The operations are `sum`, `mean`, `min`, `max` and `count`.

```
pivot region, year: sum sales
```

crosses the two columns: one row per region, one column per year. The result is drawn like any table, as bars or curves.
