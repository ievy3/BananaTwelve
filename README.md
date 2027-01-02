<p align="center"><strong>English</strong> · <a href="README.ko.md">한국어</a></p>

<h1 align="center"><img src="packaging/banner/banner.png" width="100%" alt="BananaTwelve: twelve cells, mind the peels"></h1>

<p align="center">
  <a href="https://github.com/ievy3/BananaTwelve/releases/latest"><img src="https://img.shields.io/github/v/release/ievy3/BananaTwelve?label=release&amp;labelColor=3e285a&amp;color=ffd23f" alt="Latest release"></a>
  <a href="https://github.com/Bananalinux/BananaLinux"><img src="https://img.shields.io/badge/BananaOS-0.8.3-ffd23f?labelColor=3e285a" alt="Tested with BananaOS 0.8.3"></a>
  <a href="#tested-on"><img src="https://img.shields.io/badge/for-RG%20DS%20%C2%B7%20RG%20DS%20Plus-ffd23f?labelColor=3e285a" alt="For the RG DS and the RG DS Plus"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-GPL--3.0--or--later-ffd23f?labelColor=3e285a" alt="License: GPL 3.0 or later"></a>
</p>

<p align="center"><strong>A quick board game on twelve cells, with banana peels to slip on.</strong><br>For the RG DS and the RG DS Plus with <a href="https://github.com/Bananalinux/BananaLinux">BananaOS</a>: the board under your finger on the bottom screen, everything you need to know on the top one.</p>

<p align="center">
  <a href="docs/img/game.png"><img src="docs/img/game.png" width="48%" alt="A game: how the pieces move and the last moves on the top screen, the board on the bottom one"></a>
  <a href="docs/img/home.png"><img src="docs/img/home.png" width="48%" alt="The first page"></a>
</p>

<details><summary>A puzzle, the look back after a game, and the light colors</summary>

<p align="center">
  <a href="docs/img/puzzle.png"><img src="docs/img/puzzle.png" width="48%" alt="A puzzle: win within a number of moves"></a>
  <a href="docs/img/review.png"><img src="docs/img/review.png" width="48%" alt="After a game: a bar for each move shows who stood better"></a>
</p>

<p align="center">
  <a href="docs/img/setup.png"><img src="docs/img/setup.png" width="48%" alt="Choosing one of five monkeys to play"></a>
  <a href="docs/img/light.png"><img src="docs/img/light.png" width="48%" alt="A game in the light colors"></a>
</p>
</details>

## What it does

- **Five computer opponents**, from Baby Monkey, who forgets half the rules, to Dr. Banana, who thinks as far as it can.
- **Two players on one handheld.** Marks at the pieces' edges show where each one can go, from both sides of the table.
- **60 puzzles:** win by force in one to five moves. Nine of ten take three or more, and a monkey on each shows how hard it is.
- **The peel rule**, which is this game's own, and **three sets of rules** to choose from: fair, open and classic.
- **Hints**, moves to take back, a warning when your chief is in danger, and an optional limit of 90 or 30 seconds a move.
- **Who stands better:** a bar moves with every move, and after the game you can go through it and see the mistakes.
- **No Wi-Fi and no account needed.** A game that is under way is kept when you quit.
- **In 10 languages:** English, German, Spanish, Finnish, Italian, Brazilian Portuguese, Russian, Simplified and Traditional Chinese, and Korean. The app starts in the language the handheld is set to. You can change it in the settings. Apart from Korean, native speakers have not checked the translations.
- Light and dark colors. The sounds are on, quiet or off as the handheld's own menu sounds are, or as you choose in the app.

## How to play

Each side has four pieces on a board of 3 by 4 cells. Take turns moving one piece by one cell.

| Piece | Moves |
|---|---|
| Chief monkey | any way |
| Pineapple | straight |
| Coconut | diagonally |
| Green banana | ahead; in the enemy camp it ripens |
| Honey banana (a ripe one) | any way except diagonally back |

- **Win** by taking the other chief, or by bringing your own into the other camp, the row at the far end, where it can't be taken with the next move.
- **What you take is yours.** Instead of moving, put a piece from your basket on an empty cell, but not in the enemy camp and not on a peel. A honey banana that was taken is a green one again.
- The same position for the third time is a **draw**, and so are 100 moves each.

### The peel rule

- **Take a banana, and you have its peel.** You can hold two. Nobody has one in hand at the start.
- When you move a piece, you can **leave a peel** on the cell it came from.
- **Any piece that steps on a peel slides** one cell further the same way, and takes an enemy that stands there. At the edge, or before a piece of its own side, it stops on the peel's cell. Either way the peel is gone.

So a peel can be a trap for a piece that comes too close, or a ramp that gives your own piece a second step.

### Three sets of rules

You choose one before each game. A game you go on with keeps the rules it began with.

| Rules | At the start | The first side's share* | Draws* |
|---|---|---|---|
| **Fair** (the default) | a peel lies before the pineapple of the side that begins | 52% | 2% |
| **Open** | no peel lies on the board | 46% | 12% |
| **Classic** | there are no peels in the whole game | 45% | 25% |

\* Clever Chimp, the fourth level, against itself in 240 to 765 games; a draw counts as half. Going first is a little harder here, and the peel makes up for it.

## Install

You need BananaOS and about 30 MB free on the card. The same download is for both handhelds.

1. Download `BananaTwelve-<version>-aarch64.zip` from the [latest release](https://github.com/ievy3/BananaTwelve/releases/latest) and unzip it.
2. Copy `BananaTwelve.sh`, the `BananaTwelve` folder and the `media` folder into `roms/ports/` on the SD card: over Wi-Fi with BananaOS's file sharing (**Settings > Network**), or with a card reader. If there is a `media` folder already, keep it and only add `media/box/BananaTwelve.png` to its `box` folder.
3. Open **BananaTwelve** in the handheld's Ports list. If it isn't there, restart the handheld.

To remove it, delete what you copied, and `home/.config/bananatwelve` for the settings and the records.

## Buttons

| Button | During a game |
|---|---|
| D-pad, A | Choose a piece and a cell |
| X | Get a peel ready: the next move leaves it behind |
| Y | A hint; once more plays it |
| L | Take back a move |
| B | Let go of the piece, or open the menu |
| Start | Menu |
| L / R | After the game: go through the moves |
| F + Start | Quit the app |

Everything on the bottom screen works by touch too: tap a piece and then a cell, or drag it.

## Tested on

- **RG DS** with BananaOS 0.8.3: both screens, touch and dragging, the buttons, quitting and going on with a game, and how long the computer thinks (Dr. Banana, the strongest, at most 1.3 seconds a move).
- **RG DS Plus:** only on a computer, at its screen size.

How it sounds to the ear, closing the lid, and hours of play are still to be checked.

**Something doesn't work?** Please [open an issue](https://github.com/ievy3/BananaTwelve/issues) with your handheld and BananaOS version. `log.txt`, `launcher.txt` and `crash.log` from `home/.config/bananatwelve` on the card help.

## Good to know

- **Updates:** with Wi-Fi, the app asks GitHub for new versions while it is open, and can put them in by itself. You can turn that off under **Settings > About and updates**. It sends nothing else.

## License and credits

BananaTwelve is made by [Noctil Patchworks (@ievy3)](https://github.com/ievy3). It is free software under the [GNU GPL](LICENSE), version 3 or later, without any warranty. The pieces, monkeys, logo and sounds are made for this app by code. What else is in it, and under which licenses, is in [THIRD-PARTY.txt](packaging/licenses/THIRD-PARTY.txt).

It belongs to the family of small shogi variants on twelve cells. It is not made by, or affiliated with, the makers of any other game or any television show.

How it is built and tested: [docs/build.md](docs/build.md) (Korean). Why the rules are as they are: [docs/design.md](docs/design.md) (Korean).
