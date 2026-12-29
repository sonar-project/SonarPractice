# SonarPractice

[![License: AGPL v3](https://img.shields.io/badge/License-AGPLv3-blue.svg)](https://www.gnu.org/licenses/agpl-3.0.html)

SonarPractice is a personal passion project, created by a musician for musicians. It was developed to bring order to the chaos of digital practice sessions. Instead of constantly switching between file explorers, audio players, notation software, and various other resources, SonarPractice allows you to bundle all your learning material into intuitive practice groups.

## Key Features

**Centralized Management:** Link Guitar Pro files, PDFs, backing tracks, images, and videos into one logical unit. Everything you need for a song or lesson is just a single click away.

### Audio Toolkit:

- **Time-Stretching:** Slow down audio tracks without changing the pitch (powered by *RubberBand*).
- **Loop Function:** Define precise regions (A-B loops) for mastering difficult passages.

**Practice Journal & Notes:**

 Log your sessions using the built-in timer and keep track of thoughts or tips in the integrated Markdown notes field.

**Planning Tool:**

 Create an individual practice plan. The reminder feature will prompt you with your planned exercises as soon as you launch the application.

## Installation

Ready-made packages are available on the [releases page](https://github.com/sonar-project/SonarPractice/releases). You do not need to install Qt to use them.

- **Windows:** installer (`SonarPractice_*_Setup.exe`), includes all required Qt libraries
- **Linux:** AppImage or `.deb` package

### Windows

1. Download the latest `SonarPractice_*_Setup.exe` from the [releases page](https://github.com/sonar-project/SonarPractice/releases).
2. Run the installer and follow the instructions. By default, SonarPractice is installed to `C:\Program Files\SonarPractice`.
3. Start SonarPractice from the Start menu.

To compile SonarPractice yourself, see [Building on Windows](#building-on-windows).

## Technical Requirements

This section is only relevant if you want to compile SonarPractice yourself. The project is designed to be platform-independent and is built on a modern C++ stack. The following libraries are required:

- **Qt 6.8 or newer** (Core, Gui, Widgets, Quick). Use your distribution's packages if they are recent enough; otherwise, and on Windows, get Qt from the [Qt Online Installer](https://www.qt.io/download-qt-installer). The Qt version shipped with older Ubuntu and Linux Mint releases (often 6.4.x) is too old.
- **Qt WebEngine** (optional): enables the interactive Guitar Pro player (score + tab + playback via alphaTab). Requires the matching **Qt WebChannel** and **Qt Positioning** packages from the Qt installer as well. Without WebEngine, SonarPractice still builds and shows the ASCII tablature preview.
- **OpenSSL 3+** (required by `libgp_parser` for GP7/GP8): Windows — `choco install openssl` (MinGW/LLVM kits: CMake auto-generates `.dll.a` import libs via `gendef`/`dlltool`); Linux — `libssl-dev`; macOS — `brew install openssl@3`.
- **libgp_parser**: system package, FetchContent, or local sibling checkout at `../libgp_parser` / `-DLIBGP_PARSER_SOURCE_DIR=...`.
- **RubberBand 4.0.0** (for precise time-stretching)
- **FFmpeg** (optional; libavformat/libavutil for stream probing — falls back to file-extension defaults when missing)

> So far, the project has been tested on Linux and Windows; macOS support is currently planned.

* **Arch Linux / Manjaro:**

You can install the required packages directly via `pacman`:

```bash 
  sudo pacman -S qt6-base rubberband ffmpeg pkgconf cmake ninja
```

* **Ubuntu / Debian / Linux Mint:**

If your release ships a Qt version older than 6.8, install Qt with the Qt Online Installer. The remaining system dependencies can be installed via apt:

```bash
sudo apt install librubberband-dev libvulkan-dev libavformat-dev libavutil-dev pkg-config
```

## Compiling

Once the dependencies are installed, you can build the project as follows:

Clone the repository
```bash
git clone https://github.com/sonar-project/SonarPractice
cd SonarPractice
```

Configure and build
```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
```

If you installed Qt with the Qt Online Installer, tell CMake where to find it when configuring, for example:
```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$HOME/Qt/6.11.2/gcc_64"
```

Start the application (Linux)
```bash
./build/SonarPractice
```

### Building on Windows

Choose a Qt kit first:

| Kit | Compiler | Guitar Pro view |
|---|---|---|
| **MSVC 2022 64-bit** | Visual Studio 2022 or its Build Tools, with the C++ workload | Interactive player (with Qt WebEngine) |
| **MinGW 64-bit** | Included in the Qt installer | ASCII tablature preview only, because Qt WebEngine is not available for MinGW |

1. Install [Git](https://git-scm.com/download/win) and clone the repository as shown above.
2. In the [Qt Online Installer](https://www.qt.io/download-qt-installer), select:
   - Qt 6.8 or newer for your kit
   - the additional library **Qt Multimedia**
   - MSVC only, for the interactive player: **Qt WebEngine**, **Qt WebChannel** and **Qt Positioning**
   - under *Tools*: **CMake** and **Ninja**, and for the MinGW kit also the matching **MinGW** compiler
3. Install OpenSSL. Use the full package, since the "Light" variant does not include the required headers:

   ```powershell
   winget install --id ShiningLight.OpenSSL.Dev -e
   ```

   Keep the default directory `C:\Program Files\OpenSSL-Win64` so that CMake finds it.

RubberBand is downloaded and built automatically, so the first configure needs an internet connection.

The following commands use Qt 6.12.1; adjust the paths to your installed versions. Run them in the repository folder.

**MSVC**, in the *x64 Native Tools Command Prompt for VS 2022*:

```bat
set "PATH=C:\Qt\6.12.1\msvc2022_64\bin;C:\Qt\Tools\CMake_64\bin;C:\Qt\Tools\Ninja;C:\Program Files\OpenSSL-Win64\bin;%PATH%"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=C:/Qt/6.12.1/msvc2022_64
cmake --build build
build\SonarPractice.exe
```

**MinGW**, in a regular Command Prompt:

```bat
set "PATH=C:\Qt\6.12.1\mingw_64\bin;C:\Qt\Tools\mingw1510_64\bin;C:\Qt\Tools\CMake_64\bin;C:\Qt\Tools\Ninja;C:\Program Files\OpenSSL-Win64\bin;%PATH%"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=g++ -DCMAKE_PREFIX_PATH=C:/Qt/6.12.1/mingw_64
cmake --build build
build\SonarPractice.exe
```

The `PATH` setting only applies to the current window. It is also needed to start the application, because Windows uses it to find the Qt and OpenSSL DLLs.

## Acknowledgments & Credits

SonarPractice is built upon the excellent work of the open-source community. A big thank you goes to the developers and projects that made this tool possible:

Qt: For the powerful framework that enables cross-platform development.

RubberBand: For the world-class audio library that allows for high-quality time-stretching.

FFmpeg: For the essential tools for audio and video stream processing.

## License

SonarPractice is licensed under the GNU Affero General Public License v3.0. This ensures that the project's source code and any derivative works remain open and accessible to the community.

## Screenshots

### Launch Hub

Here you can see the central dashboard where your practice groups are organized.

![SonarPractice Launch Hub](img/sonarpractice-launch-hub.png)

### Audio Toolkit

The configuration view for audio files, allowing for precise control and practice management.

![SonarPractice Audio Configure](img/sonarpractice-audio-configure.png)

> *Screenshots show local user data for demonstration purposes.*
