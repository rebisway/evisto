# The four seasons of Japan: the guide

A presentation in Japanese, where each season is a picture drawn and animated by a Python script, followed by a chart of the climate of Tokyo and a reading quiz. The pictures are made of polygons, circles and lines: **no image file** is used.

![The four seasons of Japan: the guide](guide-title.png)

## Before you start

1. Allow the scripts when Evisto asks. They are plain Python, and you can read them in the **Python scripts** window (**Edit** menu).
2. Leave creation mode with **Ctrl+E**, so that a click uses the controls instead of selecting them.
3. Move with the arrow keys, or click a slide. **C** shows the whole talk.

The texts are in Japanese. The slides are laid out as a *wheel*: move with the arrow keys, and use the mouse wheel to zoom in and out.

## 1. Spring 春

![Spring 春](guide-spring.png)

**What you see.** Cherry blossoms against a night sky: a trunk, a branch, a moon, and petals that fall and turn.

**Try.** Watch a petal: it falls at its own pace, swings from side to side and seems to turn, as if seen from the side. Under the picture, a list of the customs of the season, in Japanese.

**The script.**

- The picture is drawn at each frame in a canvas of its own units (`ui.begin_canvas((-9, 9), (-5, 5), equal=False, background=...)`).
- The tree is two `ui.polyline` lines and five `ui.circle` blossoms.
- `petals` is a list of 45 tuples *(x, y, speed, phase)*, made at the start with `random.seed(4)`: the same petals every time, but each one different.
- A petal is an ellipse of eight points, turned by an angle that grows with `ui.time()` and flattened by `abs(cos(...))`: the polygon is recomputed for every petal at each frame.
- `% 11` brings a petal that has fallen back to the top.

## 2. Summer 夏

![Summer 夏](guide-summer.png)

**What you see.** A night sky and fireworks.

**Try.** Click in the sky: one more rocket goes up where you clicked. The slide also fires its own every second or so.

**The script.**

- `shells` holds the rockets: *(start time, x, height, colour, number of sparks)*. At each frame, the age of a rocket (`t - start`) tells what to draw: under 1 s, a rising dot; then two rings of sparks that fly out and fade, until 3.2 s, when it is removed.
- The rocket slows down on its way up: `1 - (1 - age) ** 2`. The sparks follow `1 - exp(-2.2 a)`: fast at first, then slower, and a little gravity pulls them down.
- Transparency is written in the colour: a two-digit hexadecimal number added to `"#RRGGBB"`.
- `ui.begin_canvas(..., mouse=True)` and `ui.mouse()` give the place of the mouse and whether the button is down; `held` keeps the previous state so that one click makes one rocket.

## 3. Autumn 秋

![Autumn 秋](guide-autumn.png)

**What you see.** The harvest moon behind the susuki grass, and maple leaves carried by the wind.

**Try.** Watch the grass: the foot of each blade stays still, and the tip leans with a wave of wind that moves along the field.

**The script.**

- A blade is a curve of nine points whose lean grows as the square of the height: `lean * (k / 8) ** 2`.
- The lean is `0.5 + 0.35 * sin(t * 1.3 + phase + x * 0.3)`: the `x * 0.3` part makes the wave travel from one blade to the next.
- `maple(x, y, size, angle)` returns the outline of a leaf with five points, alternating a long and a short radius.
- Each leaf crosses the screen with `% 20` and swings up and down with a sine.

## 4. Winter 冬

![Winter 冬](guide-winter.png)

**What you see.** Mount Fuji under the snow. The flakes near you are larger and fall faster than the far ones.

**Try.** Look at the speed of two flakes of different sizes: it is the depth effect.

**The script.**

- Each of the 130 flakes has a `depth` between 0 (far) and 1 (near). It sets both the speed, `0.5 + depth`, and the size, `2 + 4 * depth`.
- The mountain is a trapezoid, the cap a polygon with a ragged edge, the snow of the ground another polygon.
- `ui.dot(place, color, size)` draws each flake; the small side-to-side motion is `0.3 * sin(t + y)`.

## 5. Climate of Tokyo 東京の気候

![Climate of Tokyo 東京の気候](guide-climate.png)

**What you see.** Monthly averages in Tokyo, from 1991 to 2020, as bars: temperature, or rain.

**Try.** Switch between **気温** (temperature) and **降水量** (rainfall). The text under the chart gives the maximum and the minimum. Rain is heavier in autumn than in the rainy season.

**The script.**

- `TEMPERATURE` and `RAIN` are two lists of twelve numbers; `shown` tells which one is drawn.
- `ui.radio("##shown", shown, [...], inline=True)` makes the two choices on one line.
- `ui.begin_chart(..., x_label="月", legend=False)` and `ui.bars("値", values, MONTHS, color=...)` draw the chart.
- `max(range(12), key=lambda i: values[i])` finds the month of the maximum, without any loop of your own.

## 6. Reading quiz 読み方クイズ

![Reading quiz 読み方クイズ](guide-quiz.png)

**What you see.** A word in kanji, three possible readings, and a score at the end.

**Try.** Choose the reading of each word: 桜, 花火, 紅葉... The answer is given at once. After the eighth word, the score is shown, and **もう一度** starts again with the words in another order.

**The script.**

- `WORDS` is a list of pairs *(kanji, reading)*. `random.sample(WORDS, len(WORDS))` shuffles it.
- `ask()` builds the three choices: two wrong readings taken from the other words, and the right one, then `random.shuffle`.
- `big(ui, text, size)` shows a large text: a small canvas whose `ui.label` can be of any size. `ui.text` writes at a fixed size.
- `answer is None` makes sure that a second click does not change the score.

## Ideas to change

- Change the colours or the number of petals, leaves and flakes: they are the first lines of each script.
- Add words to `WORDS` in the quiz.
- Add a fifth picture, for the rainy season, with falling lines for the rain.

To write your own, read the **Python scripts tutorial** and the **Python API reference** that come with Evisto (the `docs` folder).
