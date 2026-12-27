# M5Stack StopWatch add-ons: Talk and Monitor

**English** | [简体中文](README.zh-CN.md)

Firmware for the [M5Stack StopWatch](https://docs.m5stack.com/en/core/StopWatch) (ESP32-S3) with two extra apps:

- **Talk** makes the watch a USB microphone. Plug it into a Mac or an iPad and speak. There is nothing to install.
- **Monitor** shows how hard a Mac is working: processor, graphics, temperature, memory and power.

<table align="center">
  <tr>
    <td align="center"><img src="docs/images/talk-muted.png" width="180" alt="Talk, muted: a crossed-out microphone inside grey rings of dots. Slide up to talk, slide down to listen"><br>Talk, muted</td>
    <td align="center"><img src="docs/images/talk-listening.png" width="180" alt="Talk, listening: a blue microphone inside blue rings of dots, with a blue light around the edge of the screen"><br>Talk, listening</td>
    <td align="center"><img src="docs/images/talk-talking.png" width="180" alt="Talk, talking: a red microphone at the top inside red rings of dots, with a red light around the edge of the screen"><br>Talk, talking</td>
    <td align="center"><img src="docs/images/monitor.png" width="180" alt="Monitor: a blue ring for the CPU at 74 percent, an orange ring for the GPU at 98 percent, and in the middle 97 degrees, 74 watts and 25 of 36 GB"><br>Monitor</td>
  </tr>
</table>

These pictures are not photos. The preview tools in this repository drew them on a computer, with the drawing code of the firmware. The numbers of Monitor are an example.

**This project is offered as it is, and nobody maintains it.** Questions and pull requests will probably get no answer. You are free to copy it and change it.

This build was flashed and started on a watch: it reaches the launcher with a clean log. In that test nobody looked at the screen, and the two apps were not opened. Talk worked as a USB microphone on an iPad and a Mac in the firmware it was taken from; Monitor has not been tried on a watch.

The same author's app that turns the watch into an eye is in another repository: [Irisling](https://github.com/yunho7687/irisling).

## Talk

1. Connect the watch to the computer or tablet with a USB-C cable that carries data.
2. Open **Talk** on the watch. A Mac may ask whether to allow the accessory: choose **Allow**.
3. The watch is now a microphone with the name **StopWatch Mic**. A Mac and an iPad use it at once. If an app has its own microphone setting, choose **StopWatch Mic** there.
4. Start a recording, a call or dictation on the computer or tablet. You can speak only while an app there is recording. Until then the watch says "No app is recording".
5. Speak, in one of two ways:

| | On the screen | With a key, yellow or blue |
| --- | --- | --- |
| **Talking:** you are heard for as long as you hold | Slide up and stay there. Lift the finger to stop. | Hold the key. Let go to stop. |
| **Listening:** you are heard until you mute it | Slide down. Slide down again to mute. | Tap the key. Tap again to mute. |

A short sound and a pulse say that you are being heard. They can be heard at the start of the recording too. The edge of the screen shines only while the computer gets sound: red for Talking, blue for Listening. While it says **Muted**, the computer gets silence. The watch never stores sound.

**To leave Talk, hold both keys together for about a second.** A Mac then goes back to the microphone it had before.

Good to know:

- Talking stops by itself after 3 minutes, in case a key is stuck. Listening has no limit.
- While Talk is open, a small drive named **STOPWATCH** appears on the computer. It holds two scripts that choose the watch as the microphone of a Mac or a Windows PC. You need them only if that did not happen by itself.
- The volume of the sounds follows **Settings → Volume** on the watch.

[More about Talk](main/apps/app_talk/README.md): every gesture, the timing, and the code.

## Monitor

Monitor needs a Mac with Apple silicon. A Mac tells a USB device nothing about itself, so a small program has to run on it. The watch brings that program along.

1. Connect the watch to the Mac and open **Monitor** on the watch. If macOS asks whether to allow the accessory, choose **Allow**.
2. On the Mac, open the drive **STOPWATCH** and double-click **Start Monitor - Mac**. A Terminal window says that the program runs. You can close the window.
3. The watch shows new numbers every second. The blue ring is the CPU and the orange ring is the GPU. In the middle are the temperature of the processor, the power of the whole Mac and the memory in use.

The program runs until you log out. It installs nothing and needs no administrator. After the next login, double-click it again. To stop it earlier, double-click it and type `s`.

**To leave Monitor, hold both keys together for about a second.**

[More about Monitor](main/apps/app_monitor/README.md)

## What else is on the watch

The launcher and **Settings** come from M5Stack's official firmware V1.0, which this one is based on. Swipe or press the keys to go through the apps, and tap one to open it. **The other official apps are not in this firmware**, and it replaces the one on your watch. [Going back](#going-back) is possible at any time.

## Which watch

The M5Stack StopWatch, C152 or C152-V11: ESP32-S3, 16 MB flash, 8 MB PSRAM, round screen with 466 x 466 pixels. The two versions have different touch chips, and the firmware finds out by itself which one is there. Which of the two the apps were tried on is not written down.

## What you need

- The watch, and a USB-C cable that carries data.
- [ESP-IDF v5.5.5](https://docs.espressif.com/projects/esp-idf/en/v5.5.5/esp32s3/get-started/index.html), the development tools of Espressif for this chip. Follow their guide for ESP32-S3.
- Git, and Python 3.8 or newer.
- A Mac with the Xcode command line tools (`xcode-select --install`), if you want Monitor. On another system the build leaves out the program for the Mac.

It has been built on macOS only, on a Mac with Apple silicon.

## Build

Use a terminal in which ESP-IDF is active. If you installed it by hand where Espressif's guide says, this does it on macOS and Linux: `. $HOME/esp/esp-idf/export.sh`. The guide calls the step "Set up the Environment Variables".

The path of the folder that you clone into must not contain a space.

```bash
git clone https://github.com/yunho7687/m5stack-stopwatch-addons.git
cd m5stack-stopwatch-addons
python3 fetch_repos.py
unset IDF_COMPONENT_LOCAL_STORAGE_URL
idf.py -DIDF_TARGET=esp32s3 build
```

- `fetch_repos.py` downloads the libraries into `components/`. The first build downloads a few more. Both need the internet and take some minutes.
- The line with `unset` is for macOS and Linux. The installer of ESP-IDF may have set this variable to a folder on your computer in which some libraries are missing, and then the build does not find them.
- The build ends with "Project build complete". The firmware is `build/stopwatch-addons.bin`.

## Flash

**1. Find the watch.** Connect it, and look for its serial port: `ls /dev/cu.usbmodem*` on macOS, `ls /dev/ttyACM*` on Linux, the Device Manager on Windows. Write what you find in place of `PORT` below.

While Talk or Monitor is open, the watch has no serial port. Leave the app first. If there is still no port, hold the power key for about 2 seconds until the green light comes on, and let go. The watch is then in download mode.

**2. Keep a copy of what is on the watch.** Do this before you flash for the first time. It reads all 16 MB, which takes a while:

```bash
esptool.py --chip esp32s3 -p PORT read_flash 0 0x1000000 my-watch-backup.bin
```

The file holds everything that the watch has saved, also the passwords of its Wi-Fi networks. Keep it to yourself.

**3. Flash.**

```bash
idf.py -p PORT flash
```

The watch keeps its settings. Do not use `erase-flash`, which deletes them. If the watch does not start by itself, press its power key once.

## Going back

**To exactly what you had**, with your copy:

```bash
esptool.py --chip esp32s3 -p PORT write_flash --flash_mode keep --flash_freq keep --flash_size keep 0 my-watch-backup.bin
```

**To M5Stack's factory firmware**, without a copy: use their tool M5Burner, as in M5Stack's guide [StopWatch Restore Factory Firmware](https://docs.m5stack.com/en/guide/stopwatch/restore_factory). The [source of that firmware](https://github.com/m5stack/M5StopWatch-UserDemo) is public too.

## What is not known, and what does not work

| | |
| --- | --- |
| Talk on a Mac and on an iPad | Tried by the author: it works at once. |
| Talk on an iPhone, on Android and on Windows | Never tried. The script for Windows has never been run. |
| Monitor on a watch | The history of the code says that it was not tried. The screen was checked on a computer. |
| Gaps in a recording | During the tests of an earlier build, seven recordings that began soon after Talk was opened had a short gap, of 14 to 19 ms where it was measured. 28 recordings with Talk open for longer had none. The cause was not found. |
| Talk and Monitor together | Not possible: each of them needs the USB port for itself. |
| Without a cable | Not possible. Both apps work over USB only, not over Bluetooth or Wi-Fi. |
| Temperature and power in Monitor | Apple does not document these values. A new macOS or another chip may hide them. A value that cannot be read shows "-" or is left out. |
| Going back with a copy | The commands are written as the tool describes them. They were not run again for this page. |
| Your own product | The watch uses the USB vendor number of Espressif with a product number from the examples of TinyUSB. That is fine at home. For something you sell, get numbers of your own. |

## The code

| Folder | What it holds |
| --- | --- |
| [`main/apps/app_talk/`](main/apps/app_talk/README.md) | Talk |
| [`main/apps/app_monitor/`](main/apps/app_monitor/README.md) | Monitor, and in `mac/` its program for the Mac |
| `main/apps/app_launcher/`, `app_setup/`, `common/` | The launcher, Settings, and what the apps share |
| `main/hal/` | The hardware: display, touch, keys, sound, power, Wi-Fi |
| [`main/assets/`](main/assets/README.md) | Fonts, icons and the startup sound |
| `tests/` | Tests that run on a computer |
| `tools/` | Previews that draw the screens on a computer, and scripts that make the icons and fonts |

The tests need no watch and no ESP-IDF, only CMake, Ninja and a C++20 compiler:

```bash
cmake -S tests -B build/tests -G Ninja && cmake --build build/tests
ctest --test-dir build/tests
```

This draws the screens as PNG files into the two folders `out`. Talk also gets a list of checks:

```bash
cmake -S tools/talk_preview -B build/talk_preview -G Ninja && cmake --build build/talk_preview
build/talk_preview/talk_preview build/talk_preview/out
cmake -S tools/monitor_preview -B build/monitor_preview -G Ninja && cmake --build build/monitor_preview
build/monitor_preview/monitor_preview build/monitor_preview/out
```

## Licence

The code is under the [MIT licence](LICENSE), © 2026 Yunho Ding and M5Stack Technology CO LTD. The fonts are under the SIL Open Font License. [THIRD_PARTY.md](THIRD_PARTY.md) names the parts that come from others.

This is a personal hobby project. It is not affiliated with or endorsed by M5Stack or Apple.

Thanks to M5Stack for the open source of the original firmware, and to those who contributed to it: Simon J. Stuart (the power light that goes out while the screen is on) and Rui Xu (the Wi-Fi settings).
