# Talk

Talk turns the watch into a wired USB microphone. It is a normal system microphone: every app on the computer can use it, several at once. The computer hears you only while you talk. Nothing has to be installed. It has been used with a Mac and with an iPad. An iPhone, Android and Windows have not been tried.

1. Connect the watch to the computer with a USB-C data cable and open **Talk** from the launcher.
2. The first time, macOS asks whether to allow the accessory. Unlock the Mac and choose **Allow**.
3. Check the microphone. macOS makes **StopWatch Mic** the default input by itself while Talk is open, and goes back to the previous one when you leave. If an app such as ChatGPT or the browser has its own microphone setting, choose **StopWatch Mic** there. To set it by hand, use **System Settings → Sound → Input**. On Windows, or if the input has been changed, open the small **STOPWATCH** drive that appears while Talk is open and double-click **Use StopWatch Mic** for Mac or Windows. The script selects the watch as the system input and installs nothing. The Windows script has never been run.
4. Leave **System Settings → Sound → Output** on the Mac speakers. The watch has no USB sound output, so it never appears there.
5. Talk, with the screen or with a button.

   **On the screen**, slide the round figure. It rests in the middle, and your finger can start anywhere:
   - **Slide up** to talk. It starts as soon as the figure reaches the top. Lift the finger, or slide back, to stop.
   - **Slide down** to start Listening, which keeps the microphone open without holding anything, or to mute it again.
   - **Slide back**, without lifting, to take back either of them: the watch returns to what it did before.

   **The yellow and the blue button** work the same:
   - **Hold** to talk, and let go when you are done.
   - **Tap** to start Listening, or to mute it again.

   Speak once the start sound and the pulse begin. Hold both buttons to leave.

The figure moves exactly as far as the finger. The top and the bottom are 80 pixels away, about 8 mm, and going back by 30 pixels takes back what was reached there, so one finger can go from one end to the other and change its mind at any time. Let go in between, and the figure springs back. A touch alone changes nothing. It only shows for 2 seconds what a slide up or down does, so a finger may rest on the screen while you hold the watch, and slide from there: one that moves less than 25 pixels in 0.8 seconds counts as resting, and the figure goes back to its place. The distances are constants in `model/talk_slide.h`. While you talk, the screen may lose the finger for up to 0.1 seconds, so a light touch is enough.

For a button, the watch first decides whether a press is a tap or a hold: let go within 0.2 seconds and it is a tap. After 0.2 seconds it is a hold, and push-to-talk begins without waiting for you to let go. No mode, sound, pulse or recording changes until a slide or a press is decided; only the picture answers at once. Push-to-talk also takes over from Listening, with the usual start sound and pulse, and the recording goes on without a gap. Sliding back to Listening keeps the recording going in the same way. What started push-to-talk also ends it: a button does nothing while you talk with the screen, and the other way round. Pressing both buttons cancels.

When the microphone is closed, the watch sends digital silence, so apps that use the default input hear nothing while Talk is open. The start sound and the pulse mean that the computer is reading the microphone. The microphone opens at the moment they begin, so they are clearly heard in the recording: at volume 85 their peak is about −12 dB. To keep them out of the recording, set `OpenMs` in `model/talk_session.h` to 165: the microphone then opens when both have died away. If no app is reading the microphone, nothing starts, there is no sound and no pulse, and the screen says why; if an app starts reading while you still hold, they come then.

When you let go, the watch sends another 0.2 seconds so the last word is complete, and then plays the end sound. A tap or slide that ends Listening closes the microphone at once, and you hear the end sound and feel a second pulse. The sounds come from the speaker of the watch and follow its volume in **Settings → Volume**; at volume 0 only the pulses remain.

While **Muted**, the computer gets digital silence. The microphone still works, and the rings on the screen move with your voice to show it, but the watch only measures how loud it is: no sample leaves it, and nothing is stored. The light at the edge of the screen shines only while the computer gets sound: blue while listening, red while you talk.

Listening has no time limit. It ends when the app stops reading the microphone, when the cable is pulled, and when you leave Talk. Holding is limited to 3 minutes, in case a button is stuck; let go and start again.

Audio only passes through short memory buffers and is never saved. The usual button sound and vibration are off in Talk, because the microphone would pick them up. The picture follows the level of what is sent, so it only moves with your voice while the computer hears you.

While Talk is open, the USB port is a microphone, so logs and flashing over USB are not available. Leaving Talk, or restarting the watch, brings the serial port back. If it does not come back, hold the power button for about 2 seconds until the green LED lights to enter download mode.

## The code

| Folder | What it holds |
| --- | --- |
| `usb/` | The microphone: USB Audio Class 1, 48 kHz, mono, 16 bits. |
| `scripts/` | The files on the drive that select the watch as the input of the computer. |
| `model/` | The logic, without any hardware: `talk_input` the buttons, `talk_slide` the screen, `talk_controls.h` both together, `talk_session` when the microphone is open. |
| `audio/` | The start and end sounds. They are calculated, not recorded: `cue_sound.h` holds three pairs, and `Chosen` selects one. |
| `view/` | The screen. |

In `view/`, `state.h` is what the screen may show, `theme.h` the colours, movements and places, `press_gather.h` the answer to a press, `slide_motion.h` where the slider is, `body.h` how the figure breathes and swells, and `paint/` paints only what has changed. The screen has five parts: `rim/` (the light around the edge), `visual/` (the rings of dots), `hints/` (what a slide does), `status/` (icon and text) and `stage/` (opening, leaving, brightness).

While USB is connected the screen stays on and only dims after a minute. On battery it dims after 20 seconds and turns off after 2 minutes; a press or touch wakes it. Talk draws straight to the panel (`main/hal/direct_display.h`), one frame for each refresh, about 59 per second.

The tests `tests/talk_*_test.cpp` run on the computer: [README.md](../../../README.md#the-code) has the commands. [`tools/talk_preview`](../../../tools/talk_preview/CMakeLists.txt) draws every state and transition of the screen there with the watch's own code and checks them, and [`tools/talk_cues`](../../../tools/talk_cues/render_cues.cpp) writes the sounds as WAV files.
