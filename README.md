# atrim
**A legal, unmodified and DRM-free copy of *Amnesia: The Dark Descent* is required.**

atrim is a free and open-source client for *Amnesia: The Dark Descent*, built on a heavily modified version of Frictional Games' HPL Engine 2. It installs over your existing copy of the game and fixes many bugs, glitches and crashes, while adding quality of life improvements and new features, including some from *Amnesia: A Machine for Pigs*.

It is optimized for much weaker and older hardware than the original game, and runs on systems as early as Windows 2000. It also supports existing custom stories, including mods made for version 1.5 and from the Steam Workshop.

For modders and developers, atrim is also an engine framework for rapid prototyping, custom content and new standalone games. See [Making Mods](#making-mods) for the documentation.

atrim is currently being maintained by one person ([@RoozerXC](https://github.com/roozerxc)). If you want to contribute to atrim, feel free to fork and submit your own pull requests, as long as everything follows the [Code of Conduct (or Anti-CoC)](CODE-OF-CONDUCT.md).

> [!IMPORTANT]
> - **atrim is based on the official *Amnesia: The Dark Descent* version 1.4.3 (1.41b) source code release from October 12th, 2020.**
> - **atrim keeps its own saves and settings in the `settings` folder of your game folder, so your existing saves from the original game won't show up automatically.**

See instructions below on how to install the atrim client and installing Steam Workshop mods for it.

For a list of changes, read [`CHANGELOG.md`](CHANGELOG.md). Special thanks are in [`THANKS.md`](THANKS.md).

## Installation Guide
### Normal Installation
1. Install *Amnesia: The Dark Descent* from DVD, Steam, GOG.com, Epic Games, or any source, provided it has the 1.2 *Justine* update.
- **Tip: You can check this after installation by searching for `ptest` in your game folder.**
2. Download the latest atrim client files found in Releases (e.g. `v1.4.666-release.zip`) and copy its contents into your *Amnesia: The Dark Descent* game folder, overwrite all files.
- **Tip: Some of the original game files will be overwritten, so make a backup of your game folder first if you want to keep them.**
3. Run `amnesia-Win32-Release.exe` for legacy systems, or `amnesia-x64-Release.exe` for modern systems.

### Installing *Amnesia: The Dark Descent - Remastered*
Installing [*Amnesia: The Dark Descent - Remastered*](https://archive.org/details/the-dark-descent-remaster-mod) is also possible with this client and it is a very easy 3-step process.
1. Backup your *Amnesia: The Dark Descent* game folder before installing *Amnesia: The Dark Descent - Remastered*.
2. Copy the *Amnesia: The Dark Descent - Remastered* files into your *Amnesia: The Dark Descent* game folder, overwrite all files.
3. Copy the atrim client files (e.g. from `v1.4.666-release.zip`) into the game folder with *Amnesia: The Dark Descent - Remastered* installed, overwrite all files.

### Installing for *Amnesia: A Machine for Pigs*
The same client also runs *Amnesia: A Machine for Pigs*, with custom stories and full conversions. It sees from the game's `config/game.cfg` which game it is in.
1. Backup your *Amnesia: A Machine for Pigs* game folder.
2. Copy the atrim client files into it like for *The Dark Descent*, **except for the files listed in [`patches/README.md`](patches/README.md#amnesia-a-machine-for-pigs)**, which would replace the game's own look.
3. Run `amnesia-Win32-Release.exe` or `amnesia-x64-Release.exe`.

> [!NOTE]
> The FBX models of the characters and enemies are supported. The first time one without a `.msh` or `.anm` file next to it is loaded, atrim reads the FBX file and saves those files for the next time.

### Installing Mods from the Steam Workshop
> [!IMPORTANT]
> **Folders of content downloaded from the Steam Workshop are numbered. As a result, they will appear on top of your Custom Story list.**
1. Go to this path: `steamapps/workshop/content/57300`
2. Copy all of the Workshop mod folders.
3. Go to the `custom_stories` folder in your game directory and paste all of them.

## Making Mods
- [`MODDING.md`](MODDING.md): settings for custom stories and full conversions, such as config files, entity variables and hard mode support.
- [`SCRIPTING.md`](SCRIPTING.md): script functions that atrim adds or changes.

## Building & Debugging
### Prerequisites
- [*Creative Labs OpenAL 1.1 Core SDK*](https://openal.org/downloads)
- [*Microsoft DirectX SDK February 2010*](https://archive.org/download/dxsdk_feb10/DXSDK_Feb10.exe)
- *Microsoft Visual Studio 2005*
- [*Microsoft Visual Studio 2005 Service Pack 1*](https://archive.org/download/vs80sp1-all-langs/SP1/)
- [*Microsoft Visual Studio 2005 + Service Pack 1 Updates*](https://archive.org/download/vs80sp1-all-langs/sp1-updates/)

You will also need to [configure the *DirectX SDK* in your *Visual C++* directories](https://stackoverflow.com/a/46762539).

### Steps
#### Dependencies
> [!IMPORTANT]
> **You must compile the dependencies first before building `atrim.sln`**
1. `git clone` the repository or download it from the **Code** button.
2. Navigate to the `HPL2/depends` folder and open the `depends.sln` Visual Studio solution file.
3. Press `F7` to build the solution. This will compile the dependencies needed for the `HPL2` project.

#### Engine and Game
1. Open the `atrim.sln` Visual Studio solution file.
2. Right click on the `amnesia` project and set it as the startup project.
3. In **Properties**, change the **Working Directory** for the `amnesia` project to your *Amnesia: The Dark Descent* install folder.
4. Press `F5` to debug the solution. This will build the `HPL2` project first, then `amnesia`, and then launch the game after building.

## License
atrim is licensed under Version 3 of the GNU General Public License (GNU GPL).

Read the license information via the **GPL-3.0 license** tab on the top, or open the [`LICENSE.md`](LICENSE.md) file.

© 2009-2010 Frictional Games. Frictional, Amnesia: The Dark Descent, Amnesia: A Machine for Pigs, and the HPL Engine software are all registered trademarks of Frictional Games. All rights reserved.
