#pragma once

// Live output core, independent of Qt Multimedia so tests can drive it with a
// device model. Each mixed game frame goes into a bounded PcmQueue, which is
// then flushed into the output device as far as the device's free space
// allows. The game frame clock stays authoritative; short device writes are
// carried over in order, and only an over-full backlog (about eight game
// frames) discards its oldest samples. QtAudioSink supplies the QAudioSink
// implementation of AudioOutputDevice.

#include "audio_mixer.hpp"
#include "pcm_queue.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

namespace shadowrun::ghidra_conversion::qt_runtime {

// Requested device buffer: about four game frames (~67 ms).
inline constexpr std::size_t kLiveOutputBufferBytes =
    kAudioSamplesPerFrame * 4U * 4U;
// PcmQueue bound: eight game frames of 16-bit stereo.
inline constexpr std::size_t kLiveQueueBytes = kAudioSamplesPerFrame * 4U * 8U;

class AudioOutputDevice {
public:
    virtual ~AudioOutputDevice() = default;
    // Opens the host's current default output (44.1 kHz, 2 ch, Int16, with
    // kLiveOutputBufferBytes requested); false when none is usable.
    virtual bool open_default() = 0;
    // Releases the open output. Must not block the game thread.
    virtual void close() = 0;
    virtual bool is_open() const = 0;
    // True once the default output changed or the open output failed.
    virtual bool needs_reopen() = 0;
    // Bytes the device accepts right now (QAudioSink::bytesFree()).
    virtual std::int64_t bytes_free() const = 0;
    // Push-mode write; returns bytes accepted (<= bytes) or negative.
    virtual std::int64_t write(const char* data, std::size_t bytes) = 0;
    // Buffer the backend actually chose, for the event-log report.
    virtual std::int64_t buffer_bytes() const = 0;
    virtual std::string id() const = 0;
};

class LiveAudioSink : public AudioSink {
public:
    explicit LiveAudioSink(std::unique_ptr<AudioOutputDevice> device);
    ~LiveAudioSink() override;
    bool ok() const { return device_ && device_->is_open(); }
    void submit(const std::int16_t* stereo, std::size_t frames) override;
    // Op 0x16: drop the game-side backlog rendered before the stop. The
    // device's own short buffer (~67 ms) is left to play out: resetting a
    // live QAudioSink here (Qt 6.9 WASAPI: QAudioSink::reset() joins the
    // render thread, which can sit in a 2 s event wait) stalls the game.
    void discard_queued() override;
    std::uint64_t dropped_frames() const { return dropped_; }
    std::size_t queued_bytes() const { return queue_.pending_bytes(); }

private:
    std::unique_ptr<AudioOutputDevice> device_;
    std::uint64_t dropped_ = 0U;
    bool reported_buffer_ = false;
    PcmQueue queue_{kLiveQueueBytes};
};

} // namespace shadowrun::ghidra_conversion::qt_runtime
