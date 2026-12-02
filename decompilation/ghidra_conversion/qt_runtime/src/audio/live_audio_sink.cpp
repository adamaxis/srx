#include "live_audio_sink.hpp"

#include <cstdlib>
#include <iostream>
#include <utility>

namespace shadowrun::ghidra_conversion::qt_runtime {

LiveAudioSink::LiveAudioSink(std::unique_ptr<AudioOutputDevice> device)
    : device_(std::move(device)) {
    if (device_) {
        device_->open_default();
    }
}

LiveAudioSink::~LiveAudioSink() {
    if (device_) {
        device_->close();
    }
}

void LiveAudioSink::discard_queued() {
    queue_.clear();
}

void LiveAudioSink::submit(const std::int16_t* stereo,
                           const std::size_t frames) {
    if (!device_) {
        return;
    }
    if (device_->needs_reopen()) {
        device_->close();
        device_->open_default();
    }
    if (!device_->is_open()) {
        return;
    }
    // Queue first, then hand the device as much as it will take; keep any
    // short-write remainder in order for the next game frame (playtest #35).
    const auto before = queue_.dropped_bytes();
    queue_.push(reinterpret_cast<const char*>(stereo), frames * 4U);
    dropped_ += (queue_.dropped_bytes() - before) / 4U;
    if (!reported_buffer_ && std::getenv("SRX_AUDIO_EVENT_LOG") != nullptr) {
        // The backend may not honour the requested size; record what it
        // chose so a live log shows how much PCM can sit ahead of the ear.
        reported_buffer_ = true;
        std::cerr << "audio.sink buffer_bytes=" << device_->buffer_bytes()
                  << " requested_bytes=" << kLiveOutputBufferBytes
                  << " device=" << device_->id() << '\n';
    }
    const auto free_bytes = device_->bytes_free();
    if (free_bytes <= 0) {
        return;
    }
    queue_.flush(static_cast<std::size_t>(free_bytes),
                 [this](const char* data, const std::size_t n) {
                     return device_->write(data, n);
                 });
}

} // namespace shadowrun::ghidra_conversion::qt_runtime
