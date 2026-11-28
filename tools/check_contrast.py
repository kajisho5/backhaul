#!/usr/bin/env python3
"""Fails when the high-contrast colours of the operator screen are not contrasty enough.

Reads the colour lines of src/app/qml/Theme.qml (high contrast first, usual second) and checks
the WCAG contrast ratio: texts need 7:1 against the backgrounds in high contrast, lines 3:1.
The usual colours are only reported.

Run from the repository root: python3 tools/check_contrast.py
"""
import re
import sys

LINE = re.compile(r'readonly property color (\w+): highContrast \? "#([0-9a-fA-F]{6})" : "#([0-9a-fA-F]{6})"')
TEXTS = ["ink", "mute", "dim", "ok", "camoff", "muted", "unstable", "lost"]
GROUNDS = ["bg", "panel", "control", "field"]


def channel(value: int) -> float:
    c = value / 255
    return c / 12.92 if c <= 0.03928 else ((c + 0.055) / 1.055) ** 2.4


def luminance(hex6: str) -> float:
    r, g, b = (int(hex6[i : i + 2], 16) for i in (0, 2, 4))
    return 0.2126 * channel(r) + 0.7152 * channel(g) + 0.0722 * channel(b)


def ratio(a: str, b: str) -> float:
    la, lb = luminance(a), luminance(b)
    return (max(la, lb) + 0.05) / (min(la, lb) + 0.05)


def main() -> int:
    high, usual = {}, {}
    for name, h, u in LINE.findall(open("src/app/qml/Theme.qml", encoding="utf-8").read()):
        high[name], usual[name] = h, u
    missing = [n for n in TEXTS + GROUNDS + ["line"] if n not in high]
    if missing:
        print("Theme.qml has no high-contrast colour for: " + ", ".join(missing))
        return 1
    problems = []
    for text in TEXTS:
        for ground in GROUNDS:
            if text == "dim" and ground != "bg":
                continue  # only drawn on a picture's ground
            r = ratio(high[text], high[ground])
            if r < 7.0:
                problems.append(f"high contrast: {text} on {ground} is {r:.2f}:1 (needs 7:1)")
    for ground in ("bg", "panel"):
        r = ratio(high["line"], high[ground])
        if r < 3.0:
            problems.append(f"high contrast: line on {ground} is {r:.2f}:1 (needs 3:1)")
    worst = min(ratio(high[t], high[g]) for t in TEXTS for g in GROUNDS if not (t == "dim" and g != "bg"))
    print(f"high contrast: lowest text ratio {worst:.2f}:1")
    for text in TEXTS:
        print(f"  usual {text} on bg: {ratio(usual[text], usual['bg']):.2f}:1")
    for p in problems:
        print(p)
    print(f"{len(problems)} problem(s)")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
