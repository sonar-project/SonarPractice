# Third-party notices

This file summarizes licenses and linking for dependencies bundled with or required by SonarPractice. It is not legal advice.

## Qt 6

- **Use:** Application framework (Quick, Multimedia, Sql, Widgets, …).
- **License:** [Qt Licensing](https://www.qt.io/licensing/) — Qt libraries are used under the **GNU Lesser General Public License (LGPL) v3**.
- **Linking:** Dynamic (shared Qt libraries from the Qt SDK / installer).

## Rubber Band Library

- **Upstream:** [breakfastquay/rubberband](https://github.com/breakfastquay/rubberband) (v4.0.0 in Windows FetchContent builds).
- **Use:** Pitch-stable tempo change for backing tracks (`AudioLib` / `RubberBandPipeline`).
- **License:** **GNU General Public License (GPL)** (see upstream `COPYING` and file headers). Not LGPL. Commercial/proprietary use requires a [separate licence from Breakfast Quay](https://breakfastquay.com/technology/license.html).
- **Linking:**
  - **Linux / Gentoo:** dynamic (`librubberband.so` via pkg-config / `media-libs/rubberband`).
  - **Windows / when pkg-config is missing:** shared library `SonarPractice_Rubberband.dll` via CMake FetchContent (`single/RubberBandSingle.cpp`, tag `v4.0.0`).

## libgp_parser

- **Upstream:** [sonar-project/libgp_parser](https://github.com/sonar-project/libgp_parser) (`find_package` when installed; otherwise FetchContent, release tag pinned in `cmake/Dependencies.cmake`).
- **Use:** Guitar Pro file import.
- **License:** **GNU Affero General Public License (AGPL) v3** (see upstream `LICENSE`).
- **Linking:** System shared library via `find_package`, or static via FetchContent when no system package is available.
- **Runtime (Windows):** Needs OpenSSL 3 (`libcrypto-3-x64.dll` / `libssl-3-x64.dll`); the Windows installer copies these next to the app.

## OpenSSL

- **Upstream:** [OpenSSL](https://www.openssl.org/).
- **Use:** Transitive dependency of `libgp_parser` (`OpenSSL::Crypto`) for GP7/GP8 score decryption.
- **License:** Apache License 2.0 (OpenSSL 3.x).
- **Linking:** Dynamic on Windows (DLLs bundled with the installer); system shared library on Linux.

## FFmpeg

- **Upstream:** [FFmpeg Project](https://ffmpeg.org/).
- **Use:** Multimedia handling for video and audio files.
- **License:** Licensed under a combination of the LGPL v2.1, GPL v2 or later, and some parts under proprietary licenses for specific codecs. Please refer to [FFmpeg's official licensing page](https://ffmpeg.org/legal.html) for more details.
- **Linking:** Typically dynamic linking (e.g., `libavcodec`, `libavformat`) via CMake's `FindFFmpeg` module.

## alphaTab (optional interactive GP player)

- **Upstream:** [coderline/alphaTab](https://github.com/CoderLine/alphaTab) (vendored under `third_party/alphatab` / `src/ui/web/alphatab`, currently **1.10.0**).
- **Use:** Score + tablature rendering and MIDI playback inside an embedded Qt WebEngine view.
- **License:** **Mozilla Public License 2.0** (see `src/ui/web/alphatab/ALPHATAB_LICENSE`).
- **Bundled assets:**
  - **Bravura** music font — SIL Open Font License (see `src/ui/web/alphatab/font/Bravura-OFL.txt`).
  - **SONiVOX SoundFont** (`sonivox.sf3`) — Apache License 2.0 (see `src/ui/web/alphatab/soundfont/LICENSE`).
- **Linking:** Not linked as native code; JS/font/soundfont are packaged as Qt resources and executed in Qt WebEngine when `Qt6::WebEngineQuick` is available at build time (`SONARPRACTICE_HAS_WEBENGINE`).
