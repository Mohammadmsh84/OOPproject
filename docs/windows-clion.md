# Circuit Relay on Windows with CLion

[Back to the project](../README.md) · [Player guide](game-guide.md) · [Download the source ZIP](https://github.com/Mohammadmsh84/OOPproject/archive/refs/heads/main.zip)

This walkthrough builds the graphical game from source on 64-bit Windows. The example uses Qt 6.11.1 with the matching MinGW 13.1.0 kit. If you have another supported version, substitute **both** your Qt kit path and its matching compiler path throughout. The project requires C++17, CMake 3.21 or later and Qt 6.4 or later with **Core, Gui, Widgets, Network and Multimedia**.

| Item | Example path |
| --- | --- |
| Project root, containing `CMakeLists.txt` | `C:\Users\USER\Desktop\OOP\OOPproject-main` |
| Desktop Qt kit | `C:\Qt\6.11.1\mingw_64` |
| MinGW toolset | `C:\Qt\Tools\mingw1310_64` |
| Debug build folder, relative to the project | `cmake-build-debug-mingw` |

Replace `USER` with your Windows account folder. If you used Git to clone the repository, your folder will typically be named `OOPproject`.

## 1. Get the project and install Qt

1. Install [CLion](https://www.jetbrains.com/clion/download/). Download the source ZIP above and choose **Extract All**. You can also clone [the repository](https://github.com/Mohammadmsh84/OOPproject) from CLion.
2. Keep the whole project together. Check that `CMakeLists.txt`, `src` and `assets` are in the same folder. The Qt resource compiler reads the portraits and city background during the build.
3. Follow the appropriate Qt installation route below.

### Add Multimedia to an existing Qt installation

1. Close running Qt applications. Open `C:\Qt` and run `MaintenanceTool.exe`. If the installation requires elevated permissions, right-click and choose **Run as administrator**.
2. Sign in to your Qt account if prompted, click **Next** and choose **Add or remove components**.
3. Expand your installed Qt version, for example **Qt 6.11.1**. Confirm that **MinGW 64-bit** is selected.
4. Under that same version, expand **Additional Libraries** and select **Qt Multimedia** and its applicable subcomponents.
5. Under **Developer and Designer Tools**, select **MinGW 13.1.0 64-bit** for the example kit, or the compiler distributed with your version.
6. Click **Next**, review the changes and select **Update**. Wait for installation to finish.

### Install Qt for the first time

1. Download the [Qt Online Installer](https://www.qt.io/download-qt-installer) for Windows, run it and sign in. Use `C:\Qt` as the installation root for these examples.
2. Choose a custom installation. Select **Qt → Qt 6.11.1 → MinGW 64-bit** and **Additional Libraries → Qt Multimedia** under the same Qt version.
3. Select the matching **MinGW 64-bit** compiler in **Developer and Designer Tools**. You can also install **CMake** and **Ninja** there. CLion's bundled versions work for this guide.
4. Accept the applicable licenses and finish installing. Check the [Qt installer instructions](https://doc.qt.io/qt-6/qt-online-installation.html) and [supported Windows toolchains](https://doc.qt.io/qt-6.11/windows.html) if the component labels differ.

### Check the kit

Open File Explorer and verify these files exist. A missing first file usually means Multimedia was omitted or installed for another kit.

```text
C:\Qt\6.11.1\mingw_64\lib\cmake\Qt6Multimedia\Qt6MultimediaConfig.cmake
C:\Qt\6.11.1\mingw_64\bin\windeployqt.exe
C:\Qt\Tools\mingw1310_64\bin\g++.exe
```

## 2. Set up the MinGW toolchain

Open the project root in CLion with **File → Open**. Go to **Settings → Build, Execution, Deployment → Toolchains**. Add a **MinGW** toolchain or edit an existing one.

| Field | Value |
| --- | --- |
| Name | `MinGW` |
| Toolset | `C:\Qt\Tools\mingw1310_64` |
| CMake | Bundled, version 3.21 or later |
| Build Tool | Detected or bundled `ninja.exe` |
| C Compiler | Detected `gcc.exe` in the toolset |
| C++ Compiler | Detected `c++.exe` or `g++.exe` in the toolset |
| Debugger | Bundled GDB |

Wait for CLion to validate the paths. Check the detected compiler directories, then press **Apply → OK**. Mixing an MSVC Qt build with MinGW causes linking errors. See [CLion toolchain setup](https://www.jetbrains.com/help/clion/how-to-create-toolchain-in-clion.html).

## 3. Configure CMake

1. Open **Settings → Build, Execution, Deployment → CMake**.
2. Create or edit the active profile. Name it `Debug-MinGW`, choose build type **Debug**, toolchain **MinGW**, generator **Ninja** (the default if shown) and build directory `cmake-build-debug-mingw`.
3. Put the following in **CMake options**. Use forward slashes and point to the kit root that contains both `bin` and `lib`.

```text
-DCMAKE_PREFIX_PATH="C:/Qt/6.11.1/mingw_64"
```

4. Press **OK**. Choose **Reload CMake Project** from the CMake toolbar or the **File** menu. Look for `Configuring done` and `Generating done` in the CMake output.
5. If CMake remembers an older compiler or Qt path, choose **Reset Cache and Reload Project**. If necessary, close CLion, rename the generated `cmake-build-debug-mingw` folder and reopen the project to regenerate it. Keep the source files and your game save intact.

See [CLion CMake profiles](https://www.jetbrains.com/help/clion/cmake-profile.html) for the corresponding settings.

## 4. Build the graphical target

1. In the target selector beside **Run**, select **circuit_relay** and the **Debug-MinGW** profile. `circuit_relay_cli` opens the terminal edition. `relay_tests` and `relay_gui_smoke` run checks. Opening `main.cpp` alone skips the project configuration.
2. If the entry is missing after CMake loads successfully, open **Run → Edit Configurations → + → CMake Application**. Set **Target** and **Executable** to `circuit_relay`.
3. Click the hammer icon to **Build** or choose **Rebuild Project**. With the example paths and single-configuration Ninja, the executable is here.

```text
C:\Users\USER\Desktop\OOP\OOPproject-main\cmake-build-debug-mingw\circuit_relay.exe
```

## 5. Make the Qt runtime available

### Deploy the DLLs and plugins beside the executable

This is the easiest way to run the game directly in File Explorer. Open the **Qt 6.11.1 (MinGW 13.1.0 64-bit) Command Prompt** or a regular Windows **Command Prompt**. The first two lines below prepare a regular CMD session. Adjust the project path before running the final line.

```bat
call "C:\Qt\6.11.1\mingw_64\bin\qtenv2.bat"
set "PATH=C:\Qt\6.11.1\mingw_64\bin;C:\Qt\Tools\mingw1310_64\bin;%PATH%"
"C:\Qt\6.11.1\mingw_64\bin\windeployqt.exe" --debug "C:\Users\USER\Desktop\OOP\OOPproject-main\cmake-build-debug-mingw\circuit_relay.exe"
```

If your kit has no `qtenv2.bat`, the explicit `PATH` line sets the paths for this session. Wait for the command to finish. Inspect the executable directory for Qt and MinGW DLLs, the **platforms** plugin for Windows, **imageformats** for JPEG support and the **multimedia** backend. Preserve the subdirectories. If you previously copied plugins by hand, move the stale copies out of the generated build folder before deploying again.

To share a build with another Windows player, build a **Release** profile in a separate folder. Copy its executable to a clean distribution folder and run the matching `windeployqt.exe --release` on that copy. Distribute the whole deployed folder with the required runtime licenses. The portraits are embedded and sound effects are synthesized locally. See [Qt deployment on Windows](https://doc.qt.io/qt-6/windows-deployment.html).

### Run from CLion using the installed kit

1. Open **Run → Edit Configurations → circuit_relay → Environment variables**. Keep the parent environment enabled.
2. Prepend the Qt and MinGW `bin` directories to the inherited Windows **Path**. The first line below shows the prefix. Append your existing Path value after the final semicolon in the environment editor. Keep the entire value in one row.
3. Set the second variable only if Windows cannot find the correct platform plugin. Leave it unset when using the plugins already deployed beside the executable.

```text
Path=C:\Qt\6.11.1\mingw_64\bin;C:\Qt\Tools\mingw1310_64\bin;
QT_QPA_PLATFORM_PLUGIN_PATH=C:\Qt\6.11.1\mingw_64\plugins\platforms
```

4. Save the configuration. If you prefer a CMD environment script, use the following syntax in a `.bat` file and select it as the [CLion toolchain environment file](https://www.jetbrains.com/help/clion/quick-tutorial-on-configuring-clion-on-windows.html). CMD expands `%PATH%`.

```bat
set "PATH=C:\Qt\6.11.1\mingw_64\bin;C:\Qt\Tools\mingw1310_64\bin;%PATH%"
set "QT_QPA_PLATFORM_PLUGIN_PATH=C:\Qt\6.11.1\mingw_64\plugins\platforms"
```

### If the window closes immediately

| Symptom | What to check |
| --- | --- |
| CMake cannot find `Qt6` or `Qt6Multimedia` | Recheck the kit root and Multimedia configuration file in steps 1 and 3. Reset the cache after changing kits. |
| A DLL is missing, Windows shows `0xc0000279` or the game exits silently | The code alone does not identify the cause. Check the Run log, verify all components are from the same 64-bit kit and redeploy the correct Debug or Release build to a clean folder. |
| Windows platform plugin error | Check `platforms\qwindows*.dll`, clear stale Qt paths and rerun deployment. Temporarily set `QT_DEBUG_PLUGINS=1` in the run configuration to see plugin diagnostics. |
| Blank portraits or missing background | Check `imageformats\qjpeg*.dll`, rebuild the full project with `assets` present and deploy again. |
| No card sound | Check the default Windows audio device, Windows volume mixer, Qt Multimedia deployment and **Settings → Sound effects / Effect volume**. Use **Cards & shop → Preview card sound**. |
| Player data is already in use | Close any running graphical or terminal instance using the same save. |

## 6. Run and play

1. Select **circuit_relay** in CLion and click the green **Run** triangle. You should see the title screen below.
2. Choose **Create account**, fill in the recovery details and solve the arithmetic challenge. You receive 20 starter cards. For a local match, log out and create a second account on the same machine.
3. Open **Play**. Choose **Local duel** or **Coin wager** for two people. For solo play, choose **Solo campaign → New campaign**, pick a character, press **Start campaign**, then **Continue campaign** on the map.
4. Hover over an unplayed hand card to read its ability below both lanes. Click a hand card and your starting block or drag the card onto your lane. Use **Cast selected spell** for effects that take no blocks.
5. When your name appears beside the strike prompt, press **Space** or click **Strike** at **75–90%** for **12 damage**.
6. Buy and upgrade cards in **Cards & shop**. Use **Edit deck** to save exactly **20 distinct cards**, including **at least 11 attacks**. Continue to the [complete rules, character abilities and card catalogue](game-guide.md).

![Circuit Relay title screen with Log in and Create account buttons](screenshots/welcome.jpg)
