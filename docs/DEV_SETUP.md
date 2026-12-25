# Developer setup (Windows)

Everything you need to build Foxy Flight Wall for the device and for the desktop simulator.

| Tool | Needed for | Where it lives |
|---|---|---|
| PlatformIO IDE (VS Code extension) | Building and flashing firmware | VS Code extensions |
| PlatformIO Core (`pio`) | Command-line builds; installed automatically by the extension | `%USERPROFILE%\.platformio` |
| MSYS2 with gcc, gdb, SDL2 | Building and debugging the desktop simulator | `C:\msys64` |
| CH340 USB driver | Talking to the board over USB (only once you have hardware) | Windows drivers |

## 1. Git and VS Code

Install [Git for Windows](https://git-scm.com/download/win) and [VS Code](https://code.visualstudio.com/)
if you don't already have them.

## 2. PlatformIO

1. In VS Code, open the Extensions view (`Ctrl+Shift+X`), search for **PlatformIO IDE**, and click
   **Install**. It also installs Microsoft's **C/C++** extension, which it depends on.
2. On first run the extension downloads its own Python and installs PlatformIO Core into
   `%USERPROFILE%\.platformio`. Progress shows in the bottom-right corner. When it says installation
   is complete, click **Reload Now**.
3. Put the `pio` command on your PATH so it works in any terminal:
   1. Find the folder that contains `pio.exe`. It's either `%USERPROFILE%\.platformio\penv\Scripts`
      or `%USERPROFILE%\.platformio\penv\bin`, depending on the installer version.
   2. Press the Windows key and search for **Edit environment variables for your account**.
   3. Select **Path** → **Edit** → **New**, paste that folder, and click **OK** in each dialog.
4. **Fully quit VS Code** (close every window) and start it again, then open a terminal and check.
   VS Code's terminals inherit PATH from VS Code itself, which only reads PATH when it starts, so
   opening a new terminal tab isn't enough.

   ```bash
   pio --version
   ```

## 3. MSYS2 (compiler, debugger and SDL2 for the simulator)

1. Install MSYS2 from [msys2.org](https://www.msys2.org/) using the default folder, `C:\msys64`.
   You can also use `winget install MSYS2.MSYS2`.
2. From the Start menu, open **MSYS2 UCRT64**. Make sure it's the UCRT64 shell, not plain MSYS2.
3. Update the package database. The window may close partway through; if it does, reopen it and run
   the command again until it reports nothing left to do.

   ```bash
   pacman -Syu
   ```

4. Install the compiler, debugger and SDL2:

   ```bash
   pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-gdb mingw-w64-ucrt-x86_64-SDL2
   ```

5. Add `C:\msys64\ucrt64\bin` to your user **Path**, the same way as in step 2.3.

   Other apps can ship their own copies of the DLLs gcc needs (Inkscape's `libmpfr-6.dll`
   and Git's `mingw64\bin` are common ones). Windows searches the **system** Path before the
   **user** Path, so if one of those apps is on the system Path, gcc loads its DLL instead.
   gcc then exits with `Error 1` and prints nothing else. The fix is to add
   `C:\msys64\ucrt64\bin` to the **system** Path (admin needed) and move it above those
   entries. For a one-off workaround, put it first in the current terminal only:

   ```powershell
   $env:Path = "C:\msys64\ucrt64\bin;" + $env:Path
   ```
6. Open a **new** Windows terminal and check:

   ```bash
   gcc --version
   ```

   ```bash
   gdb --version
   ```

   Then check that both resolve to `C:\msys64\ucrt64\bin`:

   ```bash
   where.exe gcc gdb
   ```

## 4. CH340 USB driver (when you have the board)

The ESP32-2432S028R uses a CH340 USB-to-serial chip.

1. Plug the board in and open **Device Manager**. If it shows up under **Ports (COM & LPT)** as
   `USB-SERIAL CH340 (COMx)`, you're done.
2. If it doesn't, install the CH340 driver from the chip maker, WCH
   ([wch-ic.com](https://www.wch-ic.com/), driver `CH341SER.EXE`), then plug the board in again.
3. If nothing appears at all, try another USB cable. Many cables only carry power.

The first `pio run -e cyd` downloads the ESP32 platform, the Arduino core and the Xtensa
compiler (several hundred MB) into `%USERPROFILE%\.platformio`. Let it finish; later builds
reuse them.

## 5. The 5" board (ESP32-S3)

Read the model off the board or its box: **FNK0115Q** is the IPS panel with capacitive touch
(environment `s3_5in_ips`), **FNK0115N** (Freenove's README also calls it R) the TN panel with resistive touch (`s3_5in_tn`).
Flash it with, for example:

```powershell
pio run -e s3_5in_tn -t upload -t monitor
```

The first build for this board downloads the ESP32-S3 Xtensa compiler
(`toolchain-xtensa-esp32s3`) and a copy of the libraries into the project's `.pio` folder. It
uses the same CH340 driver as above.

If the serial monitor says no PSRAM was found, check the marking on the module's metal lid:
`N16R8` matches the settings in `platformio.ini`; for `N8R2`, change
`board_build.arduino.memory_type` to `qio_qspi`.

### Updating over Wi-Fi

Once a 5" board has been flashed by cable, later versions can be installed from a browser:

1. Build the file for that board's screen: `pio run -e s3_5in_tn` (or `-e s3_5in_ips`). It is
   `.pio/build/<environment>/firmware.bin`.
2. On the board, open **Settings > Update**. It shows an address and a 4-digit code.
3. On a phone or computer on the same Wi-Fi, open the address, enter the code, choose the file
   and click **Upload**.
4. The board restarts. Leave it powered for at least 30 seconds, or it goes back to the previous
   version.

The text shifts around the screen while the file is being written; that is expected, so don't
unplug the board. The file contains everything in `secrets.h`, so send it privately and never
attach it to a release. More detail: [HANDOFF-ota.md](HANDOFF-ota.md).

## 6. Secrets for live flight data (both boards need this)

The device builds read Wi-Fi, OpenSky and location settings from `src/platform/esp32/secrets.h`.
That file is gitignored, so a fresh clone doesn't have it and the build stops with an
instruction to create it.

1. Copy `src/platform/esp32/secrets.example.h` to `src/platform/esp32/secrets.h`.
2. Fill in your 2.4 GHz Wi-Fi name and password, your latitude and longitude in decimal degrees,
   and your OpenSky OAuth client ID and secret.
3. Create the OpenSky client in your account on <https://opensky-network.org> (look for the API
   client option in your account settings). Keep the secret private.
4. Run `git status` and check that `secrets.h` is not listed.

The simulator and the tests never read this file: they use the built-in demo data.

## 7. Git identity (one time per machine)

```bash
git config --global user.name "Your Name"
```

```bash
git config --global user.email "<id>+<username>@users.noreply.github.com"
```

```bash
git config --global init.defaultBranch main
```

Your GitHub noreply address is shown under GitHub → Settings → Emails.
