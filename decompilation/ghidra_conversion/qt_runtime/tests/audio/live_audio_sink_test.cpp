// Drives the live output core (LiveAudioSink: the same PcmQueue, push-mode
// flush and op 0x16 discard QtAudioSink runs on Windows) against a model of
// Qt 6.9.1's WASAPI push sink, and checks what a listener would hear when
// the opening is skipped with Start. Headless: no audio device is opened.
//
// Qt 6.9.1 QWASAPIAudioSinkStream, push mode (qwindowsaudiosink.cpp,
// qaudiosystem_platform_stream_support.cpp):
//   * QAudioSink::start() returns a QIODevice that writes into a ring buffer
//     of setBufferSize() bytes; bytesFree() is that ring's free space.
//   * A render thread waits on the WASAPI event (WaitForSingleObject, 2 s
//     timeout) and moves one device period (~10 ms) per event from the ring
//     into the client buffer, padding silence when the ring is empty.
//   * stop() (DrainRingbuffer) returns at once; the old stream keeps playing
//     its ring in the background until empty.
//   * reset() (DiscardRingbuffer) stops the client and joins the render
//     thread; the thread only wakes from its 2 s wait timeout, so the caller
//     (the game thread) blocks for up to ~2 s.
#include "live_audio_sink.hpp"

#include "audio_mixer.hpp"
#include "audio_resources.hpp"
#include "gems_commands.hpp"
#include "enums.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

namespace {

using namespace shadowrun::ghidra_conversion::qt_runtime;

int failures = 0;
void check(const bool condition, const std::string& what) {
    if (!condition) {
        ++failures;
        std::cerr << "FAIL: " << what << '\n';
    }
}

const std::filesystem::path kAssets(SHADOWRUN_GHIDRA_ASSET_ROOT);

AudioResourceBank make_bank() {
    static const auto paths = [] {
        std::map<std::string, std::filesystem::path> result;
        std::ifstream file(kAssets / "resources.tsv");
        std::string line;
        while (std::getline(file, line)) {
            std::istringstream row(line);
            std::string alias, path;
            std::getline(row, alias, '\t');
            std::getline(row, path, '\t');
            result[alias] = kAssets / path;
        }
        return result;
    }();
    AudioResourceBank bank([](const std::string_view alias) {
        const auto found = paths.find(std::string(alias));
        return found == paths.end() ? std::filesystem::path{} : found->second;
    });
    bank.load_manifest(kAssets / "audio" / "audio_manifest.tsv");
    return bank;
}

constexpr std::size_t kBytesPerFrame = 4U;            // Int16 stereo
constexpr std::size_t kDevicePeriodFrames = 441U;     // 10 ms WASAPI period
constexpr double kRenderThreadWaitMs = 2000.0;        // WaitForSingleObject

// What the listener hears plus how the device was used, shared with the
// test after LiveAudioSink takes ownership of the device.
struct WasapiListener {
    std::vector<std::int16_t> heard;      // interleaved stereo
    std::deque<std::int16_t> ring;        // open stream's ring buffer
    std::deque<std::int16_t> draining;    // stopped stream still playing
    std::size_t ring_capacity_samples = 0U;
    double game_thread_blocked_ms = 0.0;
    int opens = 0;
    int resets = 0;
    bool reopen_requested = false;

    // Advance the render clock by `frames` sample frames, one device period
    // at a time: each period takes what the rings hold and pads silence.
    void render(std::size_t frames) {
        while (frames > 0U) {
            const auto period = std::min(frames, kDevicePeriodFrames);
            for (std::size_t i = 0U; i < period * 2U; ++i) {
                std::int32_t sample = 0;
                if (!ring.empty()) {
                    sample += ring.front();
                    ring.pop_front();
                }
                if (!draining.empty()) {
                    sample += draining.front();
                    draining.pop_front();
                }
                heard.push_back(static_cast<std::int16_t>(
                    std::clamp<std::int32_t>(sample, -32768, 32767)));
            }
            frames -= period;
        }
    }
};

class WasapiPushModel final : public AudioOutputDevice {
public:
    explicit WasapiPushModel(WasapiListener& listener) : l_(listener) {}

    bool open_default() override {
        // inferRingbufferBytes keeps a request above its minimum (two
        // periods); 11,760 bytes is far above that.
        l_.ring_capacity_samples = std::max(
            kLiveOutputBufferBytes, 2U * kDevicePeriodFrames * kBytesPerFrame) / 2U;
        l_.ring.clear();
        open_ = true;
        ++l_.opens;
        return true;
    }
    void close() override {
        // QAudioSink::stop(): DrainRingbuffer, non-blocking.
        l_.draining.insert(l_.draining.end(), l_.ring.begin(), l_.ring.end());
        l_.ring.clear();
        open_ = false;
    }
    // QAudioSink::reset() + start(), as 0aa0d0dde called on every op 0x16.
    // Not part of AudioOutputDevice; kept to document the cost.
    void reset_and_restart() {
        ++l_.resets;
        l_.ring.clear();
        l_.game_thread_blocked_ms += kRenderThreadWaitMs;
        l_.render(static_cast<std::size_t>(
            kRenderThreadWaitMs / 1000.0 * kAudioSampleRate)); // client stopped
    }
    bool is_open() const override { return open_; }
    bool needs_reopen() override {
        const bool requested = l_.reopen_requested;
        l_.reopen_requested = false;
        return requested;
    }
    std::int64_t bytes_free() const override {
        return open_ ? static_cast<std::int64_t>(
                           (l_.ring_capacity_samples - l_.ring.size()) * 2U)
                     : 0;
    }
    std::int64_t write(const char* data, const std::size_t bytes) override {
        if (!open_) {
            return -1;
        }
        const auto free_samples = l_.ring_capacity_samples - l_.ring.size();
        const auto samples = std::min(bytes / 2U, free_samples);
        const auto* pcm = reinterpret_cast<const std::int16_t*>(data);
        l_.ring.insert(l_.ring.end(), pcm, pcm + samples);
        return static_cast<std::int64_t>(samples * 2U);
    }
    std::int64_t buffer_bytes() const override {
        return static_cast<std::int64_t>(l_.ring_capacity_samples * 2U);
    }
    std::string id() const override { return "wasapi-model"; }

private:
    WasapiListener& l_;
    bool open_ = false;
};

std::int32_t peak(const std::vector<std::int16_t>& heard, std::size_t begin,
                  std::size_t end) {
    std::int32_t result = 0;
    end = std::min(end, heard.size());
    for (auto i = begin; i < end; ++i) {
        result = std::max(result, std::abs(static_cast<std::int32_t>(heard[i])));
    }
    return result;
}

// Opening Start skip as the host issues it (ROM 0x59CFE route): the Start
// edge, 0x131C's 34-frame picture fade with the scene's song still keyed,
// 0x59D0A's 0x53126, 0x07F0's 0x53126, 8 setup frames, then play_music 0x0F.
void live_sink_opening_skip_wasapi() {
    constexpr auto kIntroSong =
        static_cast<std::uint16_t>(srx::MusicId::INTRO_PAGE_1);
    constexpr auto kFieldSong =
        static_cast<std::uint16_t>(srx::MusicId::FIELD_0F);
    constexpr std::uint64_t kFramesBeforeStart = 300U;   // emulator skip1
    constexpr std::uint64_t kStartExitPaletteFrames = 34U;
    constexpr std::uint16_t kFieldSongSetupFrames = 8U;
    constexpr std::uint64_t kFramesAfterFieldSong = 90U;
    // Listener latency the device may add: its ring (4 frames) plus one
    // period and a frame of rounding.
    constexpr std::size_t kListenerLatencySamples =
        (kLiveOutputBufferBytes / 2U) + 2U * kDevicePeriodFrames +
        2U * kAudioSamplesPerFrame;

    auto bank = make_bank();
    AudioMixer mixer(bank, true);
    GemsCommandLayer gems(mixer);
    WasapiListener listener;
    LiveAudioSink sink(std::make_unique<WasapiPushModel>(listener));
    check(sink.ok(), "skip: modelled WASAPI output opened");

    // heard_at[f]: listener sample index when game frame f was submitted.
    std::vector<std::size_t> heard_at;
    const auto frame = [&] {
        heard_at.push_back(listener.heard.size());
        gems.advance_frame(&sink);
        listener.render(kAudioSamplesPerFrame);
    };

    gems.play_music(kIntroSong);
    for (std::uint64_t f = 0U; f < kFramesBeforeStart; ++f) {
        frame();
    }
    const auto start_frame = mixer.frame();
    // Host hook at the Start edge (startup_callbacks_.opening_intro.
    // start_exit_audio -> AudioPlaybackService::fade_out_skipped_scene).
    gems.fade_active_voices(kSceneSkipAudioFadeFrames);
    for (std::uint64_t f = 0U; f < kStartExitPaletteFrames; ++f) {
        frame();
    }
    gems.fade_out();
    gems.fade_out();
    gems.wait_frames(kFieldSongSetupFrames);
    gems.play_music(kFieldSong);
    std::optional<std::uint64_t> field_song_frame;
    for (std::uint64_t f = 0U; f < 200U; ++f) {
        frame();
        if (!field_song_frame) {
            for (const auto& event : mixer.events()) {
                if (event.op == AudioOp::start && event.id == kFieldSong) {
                    field_song_frame = event.frame;
                }
            }
        } else if (mixer.frame() > *field_song_frame + kFramesAfterFieldSong) {
            break;
        }
    }
    check(field_song_frame.has_value(), "skip: 0x0F started after the fades");
    if (!field_song_frame) {
        return;
    }
    const auto heard_start = heard_at[start_frame];
    const auto heard_song = heard_at[*field_song_frame];
    check(peak(listener.heard,
               heard_start - 10U * 2U * kAudioSamplesPerFrame, heard_start) > 0,
          "skip: the intro song is audible before Start");
    const auto silent_from = heard_at[start_frame + kSceneSkipAudioFadeFrames] +
                             kListenerLatencySamples;
    const auto leftover = peak(listener.heard, silent_from, heard_song);
    if (leftover != 0) {
        std::size_t last = silent_from;
        for (auto i = silent_from; i < heard_song; ++i) {
            if (listener.heard[i] != 0) {
                last = i;
            }
        }
        std::cerr << "skip: intro audio heard until "
                  << (static_cast<double>(last - heard_start) / 2.0 /
                      kAudioSampleRate * 1000.0)
                  << " ms after Start (peak " << leftover << ")\n";
    }
    check(leftover == 0,
          "skip: the listener hears no intro audio from Start + " +
              std::to_string(kSceneSkipAudioFadeFrames) +
              " frames (+ device latency) until 0x0F");
    check(peak(listener.heard, heard_song,
               heard_song + kListenerLatencySamples +
                   30U * 2U * kAudioSamplesPerFrame) > 0,
          "skip: 0x0F is audible once it starts");
    check(listener.game_thread_blocked_ms == 0.0,
          "skip: op 0x16 never blocks the game thread on the device (blocked " +
              std::to_string(listener.game_thread_blocked_ms) + " ms)");
    check(listener.opens == 1, "skip: the output was not torn down");
    check(sink.dropped_frames() == 0U, "skip: no PCM overflow drops");
}

// A plain op 0x16 (no skip hook): after the key-off tail the listener hears
// silence within the device latency, without any device reset.
void live_sink_stop_all_wasapi() {
    constexpr auto kSong = static_cast<std::uint16_t>(srx::MusicId::FIELD_0F);
    auto bank = make_bank();
    AudioMixer mixer(bank, true);
    GemsCommandLayer gems(mixer);
    WasapiListener listener;
    LiveAudioSink sink(std::make_unique<WasapiPushModel>(listener));
    std::vector<std::size_t> heard_at;
    const auto frame = [&] {
        heard_at.push_back(listener.heard.size());
        gems.advance_frame(&sink);
        listener.render(kAudioSamplesPerFrame);
    };
    gems.play_music(kSong);
    for (int f = 0; f < 120; ++f) {
        frame();
    }
    const auto stop_frame = mixer.frame();
    gems.stop_all();
    for (int f = 0; f < 60; ++f) {
        frame();
    }
    const auto tail_frames =
        (kAudioReleaseSamples + kAudioSamplesPerFrame - 1U) /
        kAudioSamplesPerFrame;
    const auto silent_from = heard_at[stop_frame + tail_frames] +
                             kLiveOutputBufferBytes / 2U +
                             2U * kDevicePeriodFrames;
    check(peak(listener.heard, silent_from, listener.heard.size()) == 0,
          "stop_all: silent after the release tail and device latency");
    check(listener.game_thread_blocked_ms == 0.0 && listener.resets == 0,
          "stop_all: no blocking device reset");
}

// Default-output change: the old stream drains its short ring in the
// background while the new one opens; nothing beyond that ring is replayed.
void live_sink_device_change_wasapi() {
    constexpr auto kSong = static_cast<std::uint16_t>(srx::MusicId::FIELD_0F);
    auto bank = make_bank();
    AudioMixer mixer(bank, true);
    GemsCommandLayer gems(mixer);
    WasapiListener listener;
    LiveAudioSink sink(std::make_unique<WasapiPushModel>(listener));
    gems.play_music(kSong);
    for (int f = 0; f < 60; ++f) {
        if (f == 30) {
            listener.reopen_requested = true;
        }
        gems.advance_frame(&sink);
        listener.render(kAudioSamplesPerFrame);
    }
    check(listener.opens == 2, "device change: reopened once");
    check(listener.draining.empty() && listener.ring.size() <=
              listener.ring_capacity_samples,
          "device change: old stream drained, no backlog grew");
    check(listener.heard.size() == 60U * 2U * kAudioSamplesPerFrame,
          "device change: render clock unaffected");
}

} // namespace

int main() {
    live_sink_opening_skip_wasapi();
    live_sink_stop_all_wasapi();
    live_sink_device_change_wasapi();
    if (failures != 0) {
        std::cerr << failures << " live audio sink check(s) failed\n";
        return 1;
    }
    std::cout << "live audio sink: all checks passed\n";
    return 0;
}
