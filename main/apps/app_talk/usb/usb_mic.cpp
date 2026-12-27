/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#include "usb_mic.h"
#include "../audio/cue_sound.h"
#include "../model/talk_controls.h"
#include "../model/talk_gate.h"
#include <apps/common/usb/script_drive.h>
#include <apps/common/usb/usb_device.h>
#include <hal/hal.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <mooncake_log.h>
#include <tusb.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <optional>

static_assert(model::TalkGate::SampleRate == USB_MIC_SAMPLE_RATE);
static_assert(model::TalkSession::OpenMs == 0 || audio_cue::Chosen.start.length < model::TalkSession::OpenMs);

namespace {

constexpr const char* Tag  = "UsbMic";
constexpr int BlockSamples = USB_MIC_SAMPLE_RATE / 200;  // 5 ms
constexpr int QueueSamples = USB_MIC_SAMPLE_RATE / 125;  // 8 ms, absorbs the block size and clock drift
constexpr uint32_t AllowMs = 300;
// Clear on the wrist, but short enough to die away before the microphone opens.
constexpr uint32_t PulseMs         = 40;
constexpr uint8_t PulseStrength    = 45;
constexpr int SpeakerLead          = 2;  // Blocks. Covers a late turn of the audio task.
constexpr int SpeakerBlocks        = 7;  // One more than the driver holds.
constexpr uint32_t TaskStackBytes  = 4096;
constexpr UBaseType_t MicPriority  = usb::Device::Priority - 1;
constexpr uint8_t EndpointIn       = 0x81;
constexpr uint8_t DriveEndpointOut = 0x02;
constexpr uint8_t DriveEndpointIn  = 0x82;
constexpr uint8_t DriveInterface   = 2;

// The TinyUSB callbacks have no context argument, and there is only one USB port.
std::atomic_bool stream_open{false};
std::atomic_bool stream_restarted{false};

// First USB Audio Class 1: microphone -> USB stream, with no volume or mute control and no output of any kind.
// Then the drive with the scripts.
constexpr int TerminalBytes = TUD_AUDIO10_DESC_INPUT_TERM_LEN + TUD_AUDIO10_DESC_OUTPUT_TERM_LEN;
constexpr int ConfigBytes   = TUD_CONFIG_DESC_LEN + TUD_AUDIO10_DESC_STD_AC_LEN + TUD_AUDIO10_DESC_CS_AC_LEN(1) +
                            TerminalBytes + 2 * TUD_AUDIO10_DESC_STD_AS_LEN + TUD_AUDIO10_DESC_CS_AS_INT_LEN +
                            TUD_AUDIO10_DESC_TYPE_I_FORMAT_LEN(1) + TUD_AUDIO10_DESC_STD_AS_ISO_EP_LEN +
                            TUD_AUDIO10_DESC_CS_AS_ISO_EP_LEN + TUD_MSC_DESC_LEN;

constexpr uint8_t ConfigDescriptor[] = {
    TUD_CONFIG_DESCRIPTOR(1, 3, 0, ConfigBytes, 0, 500),
    TUD_AUDIO10_DESC_STD_AC(0, 0, usb::Device::ProductString),
    TUD_AUDIO10_DESC_CS_AC(0x0100, TerminalBytes, 1),
    TUD_AUDIO10_DESC_INPUT_TERM(1, AUDIO_TERM_TYPE_IN_GENERIC_MIC, 0, 1, AUDIO10_CHANNEL_CONFIG_NON_PREDEFINED, 0, 0),
    TUD_AUDIO10_DESC_OUTPUT_TERM(2, AUDIO_TERM_TYPE_USB_STREAMING, 0, 1, 0),
    TUD_AUDIO10_DESC_STD_AS_INT(1, 0, 0, 0),
    TUD_AUDIO10_DESC_STD_AS_INT(1, 1, 1, 0),
    TUD_AUDIO10_DESC_CS_AS_INT(2, 1, AUDIO10_DATA_FORMAT_TYPE_I_PCM),
    TUD_AUDIO10_DESC_TYPE_I_FORMAT(1, 2, 16, USB_MIC_SAMPLE_RATE),
    TUD_AUDIO10_DESC_STD_AS_ISO_EP(EndpointIn, uint8_t(TUSB_XFER_ISOCHRONOUS) | uint8_t(TUSB_ISO_EP_ATT_ASYNCHRONOUS),
                                   USB_MIC_PACKET_BYTES, 1, 0),
    TUD_AUDIO10_DESC_CS_AS_ISO_EP(0, AUDIO10_CS_AS_ISO_DATA_EP_LOCK_DELAY_UNIT_UNDEFINED, 0),
    TUD_MSC_DESCRIPTOR(DriveInterface, 0, DriveEndpointOut, DriveEndpointIn, 64),
};
static_assert(sizeof(ConfigDescriptor) == ConfigBytes);

// With TinyUSB's example product ID for an audio device.
constexpr usb::Device::Info DeviceInfo = {
    .productId     = 0x4010,
    .version       = 0x0101,
    .product       = "StopWatch Mic",
    .configuration = ConfigDescriptor,
};

}  // namespace

/* -------------------------------------------------------------------------- */
/*                              TinyUSB callbacks                             */
/* -------------------------------------------------------------------------- */
extern "C" {

void tud_umount_cb()
{
    stream_open = false;
}

bool tud_audio_set_itf_cb(uint8_t, const tusb_control_request_t* request)
{
    const bool open = tu_u16_low(request->wValue) != 0;
    if (open) stream_restarted = true;
    stream_open = open;
    return true;
}

}  // extern "C"

/* -------------------------------------------------------------------------- */
/*                                   Session                                  */
/* -------------------------------------------------------------------------- */
namespace usb {

namespace {

// What the picture shows of a slide. Small enough to be read as a whole while the audio task writes it.
struct SlidePicture {
    static constexpr float Pixel = 16.0f;
    int16_t middle               = 0;
    bool follows                 = false;
    bool hints                   = false;
};

}  // namespace

struct UsbMic::Session {
    ~Session();

    bool start();
    // The computer has opened the stream, and the queue has been filled for it.
    bool isListening() const;

    std::atomic_bool allowed{false};
    std::atomic<uint32_t> allowed_until{0};
    std::atomic_bool blocked{false};
    std::atomic<model::TalkSession::Phase> phase{model::TalkSession::Phase::Off};
    std::atomic_bool pressing{false};
    std::atomic<SlidePicture> slide{SlidePicture{}};
    std::atomic_int level{0};

private:
    std::atomic_bool _stopping{false};
    std::atomic_bool _running{false};
    bool _codec_started = false;
    std::optional<Device> _device;

    model::TalkControls _controls;
    model::TalkSession _talk;
    model::TalkGate _gate;
    audio_cue::Player _cues{audio_cue::Chosen, USB_MIC_SAMPLE_RATE};
    int _speaker_rest   = 0;  // Blocks to leave out.
    bool _speaker_ahead = false;

    bool startMicTask();
    void micTask();
    bool updateTalk();
    void alignQueue();
    void send(const int16_t* samples, std::size_t count);
    void feedSpeaker();
};

bool UsbMic::Session::start()
{
    stream_open      = false;
    stream_restarted = false;
    insertScriptDrive();

    _codec_started = GetHAL().startMicStream(USB_MIC_SAMPLE_RATE);
    if (!_codec_started) return false;

    return _device.emplace().start(DeviceInfo) && startMicTask();
}

UsbMic::Session::~Session()
{
    if (_device) _device->disconnect();
    _stopping = true;
    while (_running) GetHAL().delay(2);
    _device.reset();
    if (_codec_started) GetHAL().stopMicStream();
}

bool UsbMic::Session::startMicTask()
{
    const auto entry = [](void* context) {
        auto& session = *static_cast<Session*>(context);
        session.micTask();
        session._running = false;  // The session may be gone after this.
        vTaskDelete(nullptr);
    };
    _running = true;
    if (xTaskCreatePinnedToCore(entry, "usb_mic_audio", TaskStackBytes, this, MicPriority, nullptr, Device::Core) ==
        pdPASS)
        return true;
    _running = false;
    mclog::tagError(Tag, "cannot start the audio task");
    return false;
}

void UsbMic::Session::micTask()
{
    std::array<int16_t, BlockSamples> input;
    std::array<int16_t, BlockSamples> output;

    while (!_stopping) {
        if (!GetHAL().readMicStream(input.data(), input.size())) {
            input.fill(0);
            GetHAL().delay(BlockSamples * 1000 / USB_MIC_SAMPLE_RATE);
        }
        _gate.process(input.data(), output.data(), output.size(), updateTalk());
        level = std::max(level.load(), _gate.peak());
        send(output.data(), output.size());
        feedSpeaker();
    }

    // Let a last cue end by itself. The writes wait until the speaker has room.
    while (_cues.playing() && _speaker_rest == 0) feedSpeaker();
    for (int i = 0; i < SpeakerBlocks; ++i) feedSpeaker();
}

bool UsbMic::Session::isListening() const
{
    return Device::isActive() && stream_open && !stream_restarted;
}

bool UsbMic::Session::updateTalk()
{
    const uint32_t now    = GetHAL().millis();
    const bool is_allowed = allowed && static_cast<int32_t>(now - allowed_until) < 0;
    if (!is_allowed) _controls.reset();
    const auto touch  = GetHAL().getTouchPoint();
    const auto event  = _controls.update({
         .now    = now,
         .yellow = GetHAL().isButtonADown(),
         .blue   = GetHAL().isButtonBDown(),
         .touch  = touch.num > 0,
         .x      = touch.x,
         .y      = touch.y,
    });
    const auto output = _talk.update({
        .now       = now,
        .event     = event,
        .allowed   = is_allowed,
        .listening = isListening(),
    });
    if (output.align) alignQueue();
    if (output.start || output.end)
        _cues.play(output.start ? audio_cue::Player::Cue::Start : audio_cue::Player::Cue::End);
    if (output.pulse) GetHAL().vibrate(PulseMs, PulseStrength);
    blocked  = _talk.blocked();
    phase    = _talk.phase();
    pressing = _controls.buttons().pressing();
    // After the phase, so that the picture never sees a slide end before it sees what has come of it.
    const auto& finger = _controls.slide();
    slide              = SlidePicture{int16_t(finger.middle() * SlidePicture::Pixel), finger.follows(), finger.hints()};
    return output.open;
}

// Drops what is waiting and fills the queue to its target. Only silence is waiting when this is called.
void UsbMic::Session::alignQueue()
{
    static constexpr std::array<int16_t, QueueSamples> silence = {};
    tud_audio_clear_ep_in_ff();
    tud_audio_n_set_ep_in_fifo_threshold(0, sizeof(silence));
    tud_audio_write(silence.data(), sizeof(silence));
}

void UsbMic::Session::send(const int16_t* samples, std::size_t count)
{
    if (!stream_open || tud_suspended()) return;

    if (stream_restarted.exchange(false)) alignQueue();
    tud_audio_write(samples, count * sizeof(int16_t));
}

void UsbMic::Session::feedSpeaker()
{
    // Another sound of the watch is playing or has just ended. Its last samples must run out first.
    if (_speaker_rest > 0) {
        --_speaker_rest;
        return;
    }
    std::array<int16_t, BlockSamples> samples{};
    if (!_speaker_ahead) {
        for (int i = 0; i < SpeakerLead; ++i) GetHAL().writeSpeakerStream(samples.data(), samples.size());
    }
    _cues.next(samples.data(), samples.size());
    _speaker_ahead = GetHAL().writeSpeakerStream(samples.data(), samples.size());
    if (!_speaker_ahead) _speaker_rest = SpeakerBlocks;
}

/* -------------------------------------------------------------------------- */
/*                                   UsbMic                                   */
/* -------------------------------------------------------------------------- */
UsbMic::UsbMic() = default;

UsbMic::~UsbMic()
{
    stop();
}

bool UsbMic::start()
{
    if (_session) return true;
    _session = std::make_unique<Session>();
    if (!_session->start()) stop();
    return _session != nullptr;
}

void UsbMic::stop()
{
    _session.reset();
}

UsbMic::Status UsbMic::status() const
{
    Status status;
    if (!_session) return status;
    status.connected = Device::isActive();
    status.listening = _session->isListening();
    status.blocked   = _session->blocked;
    status.pressing  = _session->pressing;

    const SlidePicture slide = _session->slide;  // Before the phase: see updateTalk().
    status.hints             = slide.hints;
    status.follows           = slide.follows;
    status.middle            = slide.middle / SlidePicture::Pixel;
    status.phase             = _session->phase;
    return status;
}

void UsbMic::allowTalk()
{
    if (!_session) return;
    _session->allowed_until = GetHAL().millis() + AllowMs;
    _session->allowed       = true;
}

void UsbMic::forbidTalk()
{
    if (_session) _session->allowed = false;
}

int UsbMic::takeLevel()
{
    return _session ? _session->level.exchange(0) : 0;
}

}  // namespace usb
