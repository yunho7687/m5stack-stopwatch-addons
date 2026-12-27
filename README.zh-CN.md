# M5Stack StopWatch 附加应用：Talk 和 Monitor

[English](README.md) | **简体中文**

给 [M5Stack StopWatch](https://docs.m5stack.com/en/core/StopWatch)（ESP32-S3）用的固件，多了两个应用：

- **Talk**：把手表变成 USB 麦克风。插到 Mac 或 iPad 上就能说话，什么都不用装。
- **Monitor**：显示一台 Mac 有多忙：处理器、显卡、温度、内存和功耗。

<table align="center">
  <tr>
    <td align="center"><img src="docs/images/talk-muted.png" width="180" alt="Talk 静音：灰色圆点组成的圆环，中间是划掉的麦克风。上滑说话，下滑聆听"><br>Talk，静音</td>
    <td align="center"><img src="docs/images/talk-listening.png" width="180" alt="Talk 聆听：蓝色圆环，中间是蓝色麦克风，屏幕边缘有蓝光"><br>Talk，聆听</td>
    <td align="center"><img src="docs/images/talk-talking.png" width="180" alt="Talk 说话：红色圆环，红色麦克风在上方，屏幕边缘有红光"><br>Talk，说话</td>
    <td align="center"><img src="docs/images/monitor.png" width="180" alt="Monitor：蓝环表示 CPU 74%，橙环表示 GPU 98%，中间是 97 度、74 瓦、36 GB 中用了 25 GB"><br>Monitor</td>
  </tr>
</table>

这些图不是照片，是仓库里的预览工具用固件自己的绘图代码在电脑上画出来的。Monitor 里的数字只是例子。

**这个项目按现状提供，没有人维护。** 提问和 pull request 很可能得不到回复。你可以随意复制和修改。

这个版本已经烧录到手表并启动过：能进入启动器，日志没有异常。那次测试没有人看屏幕，也没有打开这两个应用。Talk 在它原来所在的固件里，曾在 iPad 和 Mac 上作为 USB 麦克风正常使用；Monitor 还没有在手表上试过。

同一作者把手表变成一只眼睛的应用在另一个仓库：[Irisling](https://github.com/yunho7687/irisling)。

## Talk

1. 用一根能传数据的 USB-C 线把手表连到电脑或平板。
2. 在手表上打开 **Talk**。Mac 可能会问是否允许连接这个配件，选**允许**。
3. 手表现在就是一个麦克风，名字是 **StopWatch Mic**。Mac 和 iPad 会马上用它。如果某个应用有自己的麦克风设置，在那里选 **StopWatch Mic**。
4. 在电脑或平板上开始录音、通话或听写。只有那边有应用正在录音时才能说话；在那之前手表显示“No app is recording”（没有应用在录音）。
5. 说话，有两种方式：

| | 在屏幕上 | 用按键，黄色或蓝色都行 |
| --- | --- | --- |
| **说话（Talking）**：按住多久，对方就听到多久 | 向上滑并停住，抬起手指就停止。 | 按住按键，松开就停止。 |
| **聆听（Listening）**：一直能听到，直到你静音 | 向下滑。再向下滑一次就静音。 | 点一下按键。再点一下就静音。 |

一声短音和一下振动表示对方已经能听到你。它们也会出现在录音的开头。只有电脑正在收到声音时，屏幕边缘才会发光：说话是红色，聆听是蓝色。显示 **Muted**（静音）时，电脑收到的是无声。手表从不保存声音。

**退出 Talk：同时按住两个按键约一秒。** Mac 随后会换回原来的麦克风。

另外：

- 说话满 3 分钟会自动停止，以防按键卡住。聆听没有时间限制。
- Talk 打开时，电脑上会出现一个叫 **STOPWATCH** 的小盘，里面有两个脚本，用来在 Mac 或 Windows 电脑上把手表选为麦克风。只有没自动选好时才需要它们。
- 提示音的音量跟随手表的 **Settings → Volume**。

[Talk 的详细说明](main/apps/app_talk/README.md)（英文）：所有手势、时间和代码。

## Monitor

Monitor 需要一台 Apple 芯片的 Mac。Mac 不会主动把自己的情况告诉 USB 设备，所以要在 Mac 上运行一个小程序。这个程序由手表带过去。

1. 把手表连到 Mac，在手表上打开 **Monitor**。如果 macOS 问是否允许连接这个配件，选**允许**。
2. 在 Mac 上打开 **STOPWATCH** 盘，双击 **Start Monitor - Mac**。终端窗口会说明程序正在运行，之后可以关掉窗口。
3. 手表每秒更新一次数字。蓝环是 CPU，橙环是 GPU；中间是处理器温度、整台 Mac 的功耗和已用内存。

程序会运行到你注销为止。它不安装任何东西，也不需要管理员权限。下次登录后再双击一次。想提前停止，就再双击它，然后输入 `s`。

**退出 Monitor：同时按住两个按键约一秒。**

[Monitor 的详细说明](main/apps/app_monitor/README.md)（英文）

## 手表上还有什么

启动器和**设置**来自 M5Stack 的官方固件 V1.0，本固件以它为基础。左右滑动或按键切换应用，点一下打开。**其他官方应用不在这个固件里**，而且它会替换手表上现有的固件。随时可以[恢复](#恢复)。

## 哪一款手表

M5Stack StopWatch，C152 或 C152-V11：ESP32-S3、16 MB 闪存、8 MB PSRAM、466 x 466 像素的圆形屏幕。两个版本的触摸芯片不同，固件会自己识别。两个应用当时是在哪个版本上试的，没有记录。

## 需要什么

- 手表，和一根能传数据的 USB-C 线。
- [ESP-IDF v5.5.5](https://docs.espressif.com/projects/esp-idf/en/v5.5.5/esp32s3/get-started/index.html)，乐鑫为这款芯片提供的开发工具。按他们的 ESP32-S3 指南安装。
- Git，以及 Python 3.8 或更新版本。
- 如果要用 Monitor：一台装有 Xcode 命令行工具的 Mac（`xcode-select --install`）。在其他系统上编译时，固件里不会包含 Mac 上的那个程序。

目前只在 macOS 上编译过，用的是 Apple 芯片的 Mac。

## 编译

在已激活 ESP-IDF 的终端里运行。如果你按乐鑫的指南手动安装在默认位置，在 macOS 和 Linux 上这样激活：`. $HOME/esp/esp-idf/export.sh`。指南里这一步叫 “Set up the Environment Variables”。

克隆到的目录，路径里不能有空格。

```bash
git clone https://github.com/yunho7687/m5stack-stopwatch-addons.git
cd m5stack-stopwatch-addons
python3 fetch_repos.py
unset IDF_COMPONENT_LOCAL_STORAGE_URL
idf.py -DIDF_TARGET=esp32s3 build
```

- `fetch_repos.py` 把依赖库下载到 `components/`。第一次编译还会再下载几个。两步都需要联网，要花几分钟。
- `unset` 那一行用于 macOS 和 Linux。ESP-IDF 的安装程序可能把这个变量设成你电脑上的一个文件夹，而那里缺少一些库，编译时就会找不到。
- 编译结束时显示 “Project build complete”。固件是 `build/stopwatch-addons.bin`。

## 烧录

**1. 找到手表。** 连上手表，查看它的串口：macOS 用 `ls /dev/cu.usbmodem*`，Linux 用 `ls /dev/ttyACM*`，Windows 看设备管理器。用它替换下面的 `PORT`。

Talk 或 Monitor 打开时，手表没有串口，请先退出应用。如果还是没有串口，按住电源键约 2 秒，直到绿灯亮起再松开，手表就进入下载模式。

**2. 备份手表里现有的内容。** 第一次烧录前先做这一步。它读出全部 16 MB，需要一些时间：

```bash
esptool.py --chip esp32s3 -p PORT read_flash 0 0x1000000 my-watch-backup.bin
```

这个文件包含手表保存的一切，也包括 Wi-Fi 密码。请自己收好，不要给别人。

**3. 烧录。**

```bash
idf.py -p PORT flash
```

手表的设置会保留。不要用 `erase-flash`，它会删掉设置。如果手表没有自己启动，按一下电源键。

## 恢复

**恢复到原来的状态**，用你的备份：

```bash
esptool.py --chip esp32s3 -p PORT write_flash --flash_mode keep --flash_freq keep --flash_size keep 0 my-watch-backup.bin
```

**恢复 M5Stack 的出厂固件**，不需要备份：用他们的工具 M5Burner，步骤见 M5Stack 的指南 [StopWatch Restore Factory Firmware](https://docs.m5stack.com/en/guide/stopwatch/restore_factory)（英文）。[出厂固件的源码](https://github.com/m5stack/M5StopWatch-UserDemo)也是公开的。

## 哪些不清楚，哪些不行

| | |
| --- | --- |
| Talk 在 Mac 和 iPad 上 | 作者试过：插上就能用。 |
| Talk 在 iPhone、Android 和 Windows 上 | 从未试过。Windows 脚本从未运行过。 |
| Monitor 在手表上 | 代码的历史记录说没有试过。画面在电脑上检查过。 |
| 录音中的间断 | 测试较早的版本时，有七段在刚打开 Talk 后就开始的录音出现了短暂间断，量过的在 14 到 19 毫秒之间。Talk 已打开一段时间后录的 28 段都没有。原因没有找到。 |
| Talk 和 Monitor 同时用 | 不行，它们都要独占 USB 口。 |
| 不插线 | 不行。两个应用都只走 USB，不走蓝牙或 Wi-Fi。 |
| Monitor 的温度和功耗 | 苹果没有公开说明这些数值，新的 macOS 或其他芯片可能读不到。读不到的显示“-”或不显示。 |
| 用备份恢复 | 命令是按工具的说明写的，写这一页时没有重新运行。 |
| 用在你自己的产品里 | 手表用的是乐鑫的 USB 厂商编号，产品编号来自 TinyUSB 的例子。自己用没问题；要拿去卖，请申请自己的编号。 |

## 代码

| 目录 | 内容 |
| --- | --- |
| [`main/apps/app_talk/`](main/apps/app_talk/README.md) | Talk |
| [`main/apps/app_monitor/`](main/apps/app_monitor/README.md) | Monitor，`mac/` 里是 Mac 上的程序 |
| `main/apps/app_launcher/`、`app_setup/`、`common/` | 启动器、设置，以及各应用共用的部分 |
| `main/hal/` | 硬件：显示、触摸、按键、声音、电源、Wi-Fi |
| [`main/assets/`](main/assets/README.md) | 字体、图标和开机声音 |
| `tests/` | 在电脑上运行的测试 |
| `tools/` | 在电脑上画出屏幕的预览工具，以及生成图标和字体的脚本 |

测试不需要手表，也不需要 ESP-IDF，只要 CMake、Ninja 和支持 C++20 的编译器：

```bash
cmake -S tests -B build/tests -G Ninja && cmake --build build/tests
ctest --test-dir build/tests
```

下面的命令把屏幕画成 PNG 文件，放进两个 `out` 文件夹。Talk 还会输出一份检查结果：

```bash
cmake -S tools/talk_preview -B build/talk_preview -G Ninja && cmake --build build/talk_preview
build/talk_preview/talk_preview build/talk_preview/out
cmake -S tools/monitor_preview -B build/monitor_preview -G Ninja && cmake --build build/monitor_preview
build/monitor_preview/monitor_preview build/monitor_preview/out
```

## 许可

代码使用 [MIT 许可证](LICENSE)，© 2026 Yunho Ding 和 M5Stack Technology CO LTD。字体使用 SIL Open Font License。来自他人的部分见 [THIRD_PARTY.md](THIRD_PARTY.md)（英文）。

这是一个个人小项目，与 M5Stack 和苹果都没有关系，也没有得到他们的认可。

感谢 M5Stack 开放原版固件的源码，也感谢为它做过贡献的人：Simon J. Stuart（亮屏时关闭电源灯）和 Rui Xu（Wi-Fi 设置）。
