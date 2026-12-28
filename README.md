# Airport Wind

The runway wind in full screen.

**English** · [Português](README.pt.md) · [Download](https://github.com/pmlgdfp/Airport-Wind/releases/latest) · [Manual in PDF](manual/Airport-Wind-Manual-EN.pdf)

![Downloads](https://img.shields.io/github/downloads/pmlgdfp/Airport-Wind/total?label=downloads)

![Airport Wind](images/cover.png)

## Install and use, in short

1. Download [`Airport-Wind-Quick.exe`](https://github.com/pmlgdfp/Airport-Wind/releases/latest/download/Airport-Wind-Quick.exe), close EuroScope and double-click it. It installs everything by itself.
2. The program opens and stays on the desktop. It follows by itself the airport where you are connected in EuroScope.
3. Without installing: download only [`Airport-Wind.exe`](https://github.com/pmlgdfp/Airport-Wind/releases/latest/download/Airport-Wind.exe) and open it.

There is also the normal installer, the `.zip` and the single files: see [Installation](#installation).

## Introduction

### What it is

**Airport Wind** is a Windows program that shows the wind at each part of the runway, the QNH, the QFE and the RVR. It fits well on a second screen.

### What it is for

- See wind, QNH and RVR from a distance.
- Tell that the runway is occupied.

### What you need

- Windows 10 or 11 and an internet connection.
- EuroScope 3.2 is only needed to follow your airport by itself.

## Installation

### What there is to download

Everything is on the project page, in [Releases](https://github.com/pmlgdfp/Airport-Wind/releases/latest). Choose **one** of these files:

| File | What it is for |
|---|---|
| [`Airport-Wind-Quick.exe`](https://github.com/pmlgdfp/Airport-Wind/releases/latest/download/Airport-Wind-Quick.exe) | Quick. Double-click it and it is done: it finds EuroScope, installs the tool and switches it on. Double-click it again to take it out. |
| [`Airport-Wind-Setup.exe`](https://github.com/pmlgdfp/Airport-Wind/releases/latest/download/Airport-Wind-Setup.exe) | Normal. Installer where you choose the folder. |
| [`Airport-Wind.zip`](https://github.com/pmlgdfp/Airport-Wind/releases/latest/download/Airport-Wind.zip) | Everything in a folder, with this manual and the licences. |
| [`Airport-Wind.exe`](https://github.com/pmlgdfp/Airport-Wind/releases/latest/download/Airport-Wind.exe) | The program. It does not need installation. |
| [`Airport-Wind.html`](https://github.com/pmlgdfp/Airport-Wind/releases/latest/download/Airport-Wind.html) | The same, to open in the browser. |
| [`Airport-Wind.dll`](https://github.com/pmlgdfp/Airport-Wind/releases/latest/download/Airport-Wind.dll) | Small plug-in that tells the program at which airport you are. |

### The quick way

1. Close EuroScope.
2. Double-click **Airport-Wind-Quick.exe** and accept the permission request of Windows. If Windows says “Windows protected your PC”, click **More info** and then **Run anyway**: the program does not have a paid signature.
3. When it says **Done**, the program opens. It stays on the desktop and in the Start menu, and follows the airport where you are connected in EuroScope.

> [!TIP]
> To take it out, open **Airport-Wind-Quick.exe** again and answer **Yes**. If the vACC sends a new package and the tool no longer appears, open it too: it switches the tool on again.

### The normal way and by hand

1. Open **Airport-Wind-Setup.exe** and press **Install**, or download only **Airport-Wind.exe** to wherever you want.
2. To make it follow your airport, copy **Airport-Wind.dll** to the **Plugins** folder of your vACC and load it in **OTHER SET** > **Plug-ins...** > **Load**.

### Removing

Open **Airport-Wind-Quick.exe** again and answer **Yes**, or use **Uninstall** in the Windows apps.

## The window

### The display in normal mode

![The display in normal mode](images/w-day-numbered.png)

| No. | What it is |
|---|---|
| **1** | Airport: click to choose another one. |
| **2** | METAR. |
| **3** | Tabs: **MAIN**, **HIST**, **MET**, **RWY** and **LVO**. |
| **4** | Wind at each end and in the middle of the runway. |
| **5** | Runway. Click to see it from the other side. |
| **6** | QNH and QFE. |
| **7** | Night mode button. |
| **8** | Button of the **RUNWAY OCCUPIED** notice. |

### Night mode

![Night mode](images/w-night-numbered.png)

### The runway occupied notice

![The runway occupied notice](images/w-daypo-numbered.png)

## Step by step

### Using it

1. Open **Airport-Wind.exe**. It fills the screen where the mouse is.
2. The airport is the one of your callsign. At a centre, it is the first one you ask with `.QD`.
3. <kbd>F11</kbd>, <kbd>Esc</kbd> or a double click on an empty place changes to a window and back.

### Night mode

1. Press **Night**, or the <kbd>N</kbd> key. Again goes back to normal.

### Runway occupied

1. When the follow me car goes to inspect the runway, press the grey button on the left or the <kbd>O</kbd> key.
2. The notice covers the display. Click it to remove it.

> [!NOTE]
> **RUNWAY OCCUPIED** is only switched on and off by hand. Landings and take-offs do not switch it on.

## If something goes wrong

| Problem | What to do |
|---|---|
| Windows does not let you open the file. | Right-click the file > **Properties** > tick **Unblock** > **OK**. |
| It shows another airport. | Click the name of the airport and choose **Automatic**, or the one you want. |

If none of this helps, open an **Issue** on the project page (https://github.com/pmlgdfp/Airport-Wind/issues).

## Source code

The program is in [`src`](src) (`python3 build.py` makes the `.exe` and the `.html`, with `pip install ziglang`) and the small plug-in in [`plugin`](plugin).

The installers are in [`installer`](installer) (NSIS). [`plugon.cpp`](installer/plugon.cpp) is what switches the plug-ins on in the EuroScope profiles.

## Licence

GPL-3.0: [LICENSE](LICENSE). The work of other people is in [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md). For flight simulation only.
