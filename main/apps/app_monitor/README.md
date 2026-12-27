# Monitor

Monitor shows the Mac at the other end of the cable, once a second: the blue ring is the CPU, the orange one the GPU, and between them stand the temperature of the processor, the power of the whole Mac and the memory in use. It needs a Mac with Apple silicon. **It has not been tried on the watch yet.**

1. Connect the watch to the Mac and open **Monitor** from the launcher. If macOS asks whether to allow the accessory, choose **Allow**.
2. Open the small **STOPWATCH** drive and double-click **Start Monitor - Mac**. A Terminal window says that it runs, and can be closed.

A Mac tells a USB device nothing about itself, so a small program has to run there. It runs in the background until you log out, needs no administrator, leaves no file behind and does nothing while the watch is away. After the next login, double-click it again. To stop it earlier, double-click it and type `s`.

Hold both buttons to leave. Monitor and Talk cannot be open together, and while Monitor is open, logs and flashing over USB are not available. It is no microphone, so the Mac keeps its own. The screen dims after a minute, and turns off after two while the Mac sleeps or the cable is out.

The temperature is the average of all sensors in the processor cores; single spots are up to 20 degrees hotter. Apple documents neither these sensors nor the power, so a new macOS or another chip may hide them. What cannot be read shows "-" or is left out.

## The code

`mac/` holds the program for the Mac, `usb/` the serial port, `model/` the format of the data, and `view/` the screen. The build compiles the program and packs it with its start script into the one file on the drive; that needs a Mac with the Xcode command line tools. [`main/apps/common/usb/`](../common/usb) takes the USB port from the serial port and gives it back, for Talk and Monitor alike. The test is `tests/monitor_stats_test.cpp`, and [`tools/monitor_preview`](../../../tools/monitor_preview/CMakeLists.txt) draws the screen on the computer.
