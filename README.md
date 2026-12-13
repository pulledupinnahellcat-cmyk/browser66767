# 67 Browser

A small desktop browser with a Google-style start page, real search, bookmarks and history. C++17 and Qt 6 Widgets.

- Type a search or a URL in the big start-page box or the address bar.
- Search runs on DuckDuckGo, so there is no API key and no account.
- `☆` in the toolbar saves the current page. Saved pages appear in the bookmarks bar.
- Bookmarks and history are stored as JSON in your application data folder.
- Search results are shown in a Google-like column. Pages open in the built-in HTML viewer.

## What works

| Feature | Status |
| --- | --- |
| Search with DuckDuckGo | Works |
| Bookmarks (add, remove, open, bar) | Works |
| History (visits, filter, delete, clear all) | Works |
| Back / forward / reload / home | Works |
| Address bar (URL or search) | Works |
| Keyboard: `Ctrl+L`, `Ctrl+D`, `Ctrl+H`, `Ctrl+R`, `Alt+Left`, `Alt+Right` | Works |
| JavaScript-heavy sites | Not supported by the built-in viewer |

The in-app page viewer renders basic HTML and links. It does not run JavaScript, so complex sites can look broken. Use **More > Open in default browser** for those. This keeps the app light: it builds anywhere Qt 6 Widgets builds, with no Qt WebEngine download.

## Build in Visual Studio 2022

1. Install **Qt 6** with the Qt Online Installer. Pick the **MSVC 2022 64-bit** kit and the **Qt 6.x.x** base package.
2. Install **Visual Studio 2022** with the **Desktop development with C++** workload and **CMake tools for Windows**.
3. In Visual Studio, choose **File > Open > Folder** and open this folder (`67-browser`).
4. Set the CMake setting `CMAKE_PREFIX_PATH` to your Qt kit, for example `C:/Qt/6.8.3/msvc2022_64`.
5. Select the `browser67.exe` target and run it.

Alternatively, use a Developer Command Prompt:

```bat
cmake -S . -B build -DCMAKE_PREFIX_PATH=C:/Qt/6.8.3/msvc2022_64
cmake --build build --config Release
build\Release\browser67.exe
```

You can also open `CMakeLists.txt` in Qt Creator and press Run.

## Build in GitHub Codespaces

The included `.devcontainer` installs Qt 6, CMake, and a small VNC desktop.

1. Create a Codespace from this repository.
2. Wait for `postCreateCommand` to finish.
3. In a terminal:

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/browser67
```

Qt needs a display. The desktop-lite feature exposes a VNC tab in the Codespaces Ports panel (port 6080), so the window appears there. If you only need a compile check, building is enough.

## Build the Windows exe on GitHub (no Windows PC needed)

The file `.github/workflows/build-windows.yml` builds `browser67.exe` on a Windows machine in GitHub's cloud and gives you the result as a download.

1. Make a new repository on GitHub (public is free).
2. Upload the contents of this folder (not the folder itself) to the repository. The workflow file must sit at the root: `.github/workflows/build-windows.yml`.

   In GitHub, folder paths use a forward slash `/`, never a backslash. The files in the repo root look like this:

   ```text
   /CMakeLists.txt
   /README.md
   /.github/workflows/build-windows.yml
   /resources/style.qss
   /src/main.cpp
   /src/MainWindow.cpp
   ```
3. Open the **Actions** tab and allow workflows if GitHub asks.
4. Click **Build Windows exe** on the left, then **Run workflow** on the right, then the green **Run workflow** button.
5. Wait about 3 to 5 minutes. Open the finished run.
6. Scroll to **Artifacts** and download **browser67-windows**. Unzip it; `browser67.exe` is inside, with the Qt DLLs beside it.

With the GitHub CLI it is shorter: `gh workflow run build-windows.yml`, then `gh run watch`, then `gh run download`.

## Build on Linux / WSL

```bash
sudo apt-get update
sudo apt-get install -y cmake ninja-build g++ qt6-base-dev libgl1-mesa-dev
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/browser67
```

## Where data lives

Bookmarks and history are JSON files in the platform application-data folder:

- Windows: `%APPDATA%\67\67Browser\`
- Linux: `~/.local/share/67/67Browser/`
- macOS: `~/Library/Application Support/67/67Browser/`

Delete those files to reset the browser. History keeps the newest 2000 visits.

## Project layout

```text
CMakeLists.txt
resources/style.qss        White Google-like theme
src/main.cpp               App setup, icon, stylesheet
src/MainWindow.h/.cpp      Window, start page, results view, navigation
src/SearchClient.h/.cpp    DuckDuckGo HTML search and parsing
src/Store.h/.cpp           Bookmark and history persistence
src/Icons.h                Hand-drawn toolbar icons
```

## Notes

- Search uses the no-JavaScript DuckDuckGo endpoint. If DuckDuckGo changes its HTML, update the regular expressions in `src/SearchClient.cpp`.
- There is no telemetry, no account and no cloud sync.
- `67 Browser` is an original project. It is not affiliated with Google.
