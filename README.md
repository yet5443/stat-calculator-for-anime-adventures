# StatCalc — Anime Adventures

StatCalc is a Windows console anti-scam calculator for checking claimed unit stat percentages in **Anime Adventures**.

## Features

- searches a unit by name or wiki link;
- reads Level 1 base stats from the wiki;
- lets you enter missing Level 1 base stats manually when the wiki is unavailable;
- calculates the percentage difference between base and current stats;
- adjusts calculations for curses;
- flags suspicious values and claims that do not add up;
- supports Russian and English interfaces.

## Download

Download the latest `statcalc.exe` from the [GitHub Pages website](https://yet5443.github.io/stat-calculator-for-anime-adventures/) or the [GitHub Releases page](https://github.com/yet5443/stat-calculator-for-anime-adventures/releases/latest).

## Usage

```text
statcalc.exe
statcalc.exe --lang ru
statcalc.exe --lang en
statcalc.exe --color
statcalc.exe --no-color
statcalc.exe "Yuji"
```

Enter a unit name or wiki link at the prompt, select the stats to check, and enter the values or percentages shown in-game.
If the wiki does not provide all base stats, StatCalc offers the same stat-selection menu and asks for a Level 1 base value only for each selected stat that is missing.

## Build from source

Requires Microsoft Visual C++ Build Tools and Windows 10/11.

```bat
build.bat
```
