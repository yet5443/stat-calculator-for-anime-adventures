# StatCalc — Anime Adventures

StatCalc is a Windows console utility for checking unit rolls in Roblox: **Anime Adventures**.

## Features

- searches a unit by name or wiki link;
- reads Level 1 base stats from the wiki;
- calculates Damage, Range and SPA differences;
- applies curse adjustments;
- displays the roll rank and anti-scam warnings;
- supports Russian and English interfaces.

## Download

Download `statcalc.exe` from the [GitHub Pages website](https://yet5443.github.io/stat-calculator-for-anime-adventures/) or from the `downloads` folder in this repository.

## Usage

```text
statcalc.exe
statcalc.exe --lang ru
statcalc.exe --lang en
statcalc.exe "Yuji"
```

Enter a unit name or wiki link at the prompt, select the stats to check, and enter the values or percentages shown in-game.

## Build from source

Requires Microsoft Visual C++ Build Tools and Windows 10/11.

```bat
build.bat
```
