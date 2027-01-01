"""Plays a test script in a disposable portable copy of Evisto. Python 3.12+, Windows, no package needed.

Usage, from the application folder:
    python tools/bridge.py game.txt samples/python-examples [--renderer vulkan|opengl] [--width 1600]
        [--height 900] [--timeout 90] [--exe bin/Release/evisto.exe] [--reference FOLDER]

The presentation (.evo, folder or presentation.json) is copied: the original and the settings do not change.
Network and hardware connections are refused, a file stands in for the clipboard, Evisto closes at the end.
The run folder printed at the end holds the screenshots, stdout.txt and data/log.txt.
Exit code 0: success. 1: failures, listed one per line with their line in the script.
--reference FOLDER: each PNG of it must match the shot of the same name. With Pillow, pixels may differ by 2
levels (graphics card rounding); without it the files must be identical. Shoot during `present`: creation
mode shows the path of the temporary copy.

Script: one command per line, # starts a comment, quote a text with spaces.
{project} is the copy of the presentation (the script must `open {project}`), {out} the run folder.
Positions are window pixels; slides (N) and elements (K) start at 1.

    wait FRAMES (60 is about 1 s) | waitfor CHANNEL VALUE [FRAMES] | expect CHANNEL VALUE
    click X Y [COUNT] [ctrl shift alt] | rclick X Y [mods] | drag X1 Y1 X2 Y2 [mods] | move X Y | wheel N
    type TEXT | key NAME [ctrl] [shift] [alt] | shot {out}/name.png (no quotes) | log TEXT | quit
    open PATH | new | save [PATH] | scripts allow|deny | connections allow|deny
    goto N [K] | next | prev | overview | zoom F | edit (creation/reading) | present
    select N [K] | add_slide TITLE | add_widget N TYPE | addshape N SHAPE X Y W H | scriptcode N K FILE
    set CHANNEL VALUE | channels FILE [TITLE] | dump | undo | redo | theme light | lang fr-fr
    exportpdf FILE [slides] | exportpng FOLDER [slides] | record movie FILE HEIGHT FPS auto
All the commands: docs/BRIDGE.ai.md.

Example:
    open {project}
    scripts allow
    edit
    goto 16
    wait 60
    click 564 358 3
    waitfor score 3 120
    shot {out}/saved.png
"""

import argparse
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path


def same_picture(expected: Path, shot: Path) -> bool:
    if expected.read_bytes() == shot.read_bytes():
        return True
    try:
        from PIL import Image, ImageChops
    except ImportError:
        return False
    with Image.open(expected) as a, Image.open(shot) as b:
        if a.size != b.size:
            return False
        # The graphics card may round a few pixels differently from one run to the next
        delta = ImageChops.difference(a.convert("RGB"), b.convert("RGB"))
        return max(high for _, high in delta.getextrema()) <= 2


def main() -> int:
    parser = argparse.ArgumentParser(description="Plays a test script in a disposable copy of Evisto.")
    parser.add_argument("script", type=Path)
    parser.add_argument("presentation", type=Path)
    parser.add_argument("--exe", type=Path, default=Path(__file__).resolve().parent.parent / "bin/Release/evisto.exe")
    parser.add_argument("--renderer", choices=("vulkan", "opengl"), default="vulkan")
    parser.add_argument("--width", type=int, default=1600)
    parser.add_argument("--height", type=int, default=900)
    parser.add_argument("--timeout", type=int, default=90)
    parser.add_argument("--reference", type=Path)
    args = parser.parse_args()

    exe = args.exe.resolve(strict=True)
    source = args.presentation.resolve(strict=True)
    if source.name == "presentation.json":
        source = source.parent
    if source.is_dir():
        if not (source / "presentation.json").is_file():
            parser.error(f"no presentation.json in {source}")
    elif source.suffix != ".evo":
        parser.error("give an .evo file, a presentation.json or its folder")
    script = args.script.read_text(encoding="utf-8-sig")
    if "{project}" not in script:
        parser.error("the script must open the {project} copy")

    # Portable copy of Evisto: the `portable` file keeps everything in the run folder
    run = Path(tempfile.mkdtemp(prefix="evisto-bridge-"))
    shutil.copy2(exe, run / "evisto.exe")
    for name in ("fonts", "lang", "icons", "dict"):
        if (exe.parent / name).is_dir():
            shutil.copytree(exe.parent / name, run / name)
    for dll in exe.parent.glob("*.dll"):
        shutil.copy2(dll, run)
    (run / "portable").touch()
    (run / "clipboard.txt").touch()
    if source.is_dir():
        shutil.copytree(source, run / "presentation")
        project = run / "presentation" / "presentation.json"
    else:
        project = Path(shutil.copy2(source, run))

    header = ["welcome done", f'clipboard "{(run / "clipboard.txt").as_posix()}"', "connections deny"]
    body = script.replace("{project}", f'"{project.as_posix()}"').replace("{out}", run.as_posix())
    (run / "run.txt").write_text("\n".join([*header, body, "quit", ""]), encoding="utf-8")

    command = [str(run / "evisto.exe"), "--renderer", args.renderer, "--width", str(args.width),
               "--height", str(args.height), "--script", str(run / "run.txt")]
    hidden = subprocess.STARTUPINFO(dwFlags=subprocess.STARTF_USESHOWWINDOW, wShowWindow=0)
    with open(run / "stdout.txt", "wb") as out, open(run / "stderr.txt", "wb") as err:
        try:
            code = subprocess.run(command, cwd=run, stdout=out, stderr=err, timeout=args.timeout,
                                  startupinfo=hidden).returncode
        except subprocess.TimeoutExpired:
            print(f"timed out after {args.timeout} s\nRun: {run}")
            return 1
    if code:
        print(f"Evisto exited with code {code}\nRun: {run}")
        return 1

    # Line numbers are those of the script given: the header is not part of it
    text = (run / "stdout.txt").read_text(encoding="utf-8", errors="replace")
    failures = [f"line {int(line) - len(header)}: {reason}"
                for line, reason in re.findall(r"^line (\d+): (.*?)\r?$", text, re.MULTILINE)]
    if args.reference:
        expected = sorted(args.reference.glob("*.png"))
        if not expected:
            failures.append(f"no PNG in {args.reference}")
        for file in expected:
            shot = run / file.name
            if not shot.is_file():
                failures.append(f"missing shot: {file.name}")
            elif not same_picture(file, shot):
                failures.append(f"different shot: {file.name}")
    print("\n".join(failures) if failures else f"OK ({args.renderer}, {len(list(run.glob('*.png')))} shots)")
    print(f"Run: {run}")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
