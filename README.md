# Lucemotion

Window motion for KDE Plasma 6. Windows open, close, minimize and resize like things with weight.

![The settings: every movement plays live beside its name](docs/picture.png)

- **Ten movements:** Zoom, Unroll, Stretch, Tilt, Drop, Pointer, Rise, Fade, the Genie that pours a window out of the taskbar and back, and a spring for resizing.
- **They turn back softly.** Reopen a window while it is still closing, and it goes on from where it is, with the speed it has.
- **Settings that show it.** Every movement plays live beside its name, with the length and bounce you set.
- **It steps aside politely.** KDE's own animations make room while Lucemotion is on. They come back when you switch it off or remove it.
- **Weak graphics:** it notices, and moves in a simpler way.

## Install

You need KDE Plasma 6.6 or newer with Wayland. Take the file for your system from **Releases** and open it with a double click, or:

| | |
|---|---|
| Ubuntu | `sudo apt install ./lucemotion_*.deb` |
| Fedora | `sudo dnf install ./lucemotion-*.rpm` |
| Arch | `sudo pacman -U lucemotion-*.pkg.tar.zst` |

Then open **Lucemotion** from the start menu and switch it on.

## After an update of KDE

KDE's window manager only loads effects that were built for exactly its version. So Lucemotion builds itself on your computer: when you install it, and again after every update of KDE. That takes about a minute and happens in the background, as a user of its own without network. This is why the package brings a compiler and KDE's building files along.

If a new KDE changes something that Lucemotion does not know yet, you simply have KDE's own animations until there is an update. The settings window tells you.

## Take it away

Remove the package like any other program (`apt remove`, `dnf remove`, `pacman -R`). KDE's own animations are back at the latest when you sign in again.

## Tested on

Ubuntu 26.04 (KDE 6.6.7), Fedora 45 with SELinux on (6.8.4) and Arch Linux (6.8.4) in December 2026, each a real installation in a virtual machine: installing and removing the package, fitting itself after an update and after a restart, builds that fail, all movements on the screen, turning back halfway, a very impatient user, switching it off while a window closes, and changing the desktop or locking the screen in the middle of a movement.

Not tried: a real graphics card, several screens, X11.

## Work on it

`src/moves.h` holds all movements, as plain maths without KDE. `tests/moves.cpp` checks them: that every window ends exactly at its place, and that turning back at any moment neither jumps nor stops. `src/effect.cpp` brings them to KDE's window manager, `src/window` are the settings, `lib/fit` builds the effect. `packages/` builds the packages.

```
g++ -std=c++20 -O2 -Isrc -o moves tests/moves.cpp && ./moves
sh tests/fit.sh
cmake -S src -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build
```

## Licence

GPL 2.0 or later, see [LICENSE](LICENSE). It works as a part of KDE's window manager KWin, which has that licence.
