// Headless unit tests for the frame-locked audio core (doc 26 phases 2-3).
#include "pcm_queue.hpp"

#include <algorithm>
#include <vector>
#include "audio_mixer.hpp"
#include "audio_resources.hpp"
#include "gems_commands.hpp"
#include <shadowrun_ghidra/core/timing_conversion.hpp>

#include <cstdint>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <optional>
#include <cstdlib>
#include <utility>
#include <sstream>
#include <string>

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

std::map<std::string, std::filesystem::path> catalog_paths() {
    std::map<std::string, std::filesystem::path> paths;
    std::ifstream file(kAssets / "resources.tsv");
    std::string line;
    while (std::getline(file, line)) {
        std::istringstream row(line);
        std::string alias, path;
        std::getline(row, alias, '\t');
        std::getline(row, path, '\t');
        paths[alias] = kAssets / path;
    }
    return paths;
}

AudioResourceBank make_bank() {
    static const auto paths = catalog_paths();
    AudioResourceBank bank([](const std::string_view alias) {
        const auto found = paths.find(std::string(alias));
        return found == paths.end() ? std::filesystem::path{} : found->second;
    });
    bank.load_manifest(kAssets / "audio" / "audio_manifest.tsv");
    return bank;
}

class CaptureSink final : public AudioSink {
public:
    void submit(const std::int16_t* stereo, std::size_t frames) override {
        sizes.push_back(frames);
        samples.insert(samples.end(), stereo, stereo + frames * 2U);
    }
    std::vector<std::size_t> sizes;
    std::vector<std::int16_t> samples;
};

std::uint64_t fnv(const std::vector<std::int16_t>& samples) {
    std::uint64_t hash = 1469598103934665603ULL;
    for (const auto sample : samples) {
        hash = (hash ^ static_cast<std::uint16_t>(sample)) * 1099511628211ULL;
    }
    return hash;
}

constexpr std::uint16_t kSelect = 0x24U;   // MenuSound.SELECT / audio.menu.command-024
constexpr std::uint16_t kMove = 0x25U;
constexpr std::uint16_t kEnding = 0x13U;   // MusicId.ENDING, has loop points
constexpr std::uint16_t kMatrix = 0x03U;   // MusicId.MATRIX
constexpr std::uint16_t kNodeMenu = 0x05U; // MusicId.NODE_MENU
constexpr std::uint16_t kFieldPersistent = 0x0AU; // MusicId.FIELD_0A
constexpr std::uint16_t kPersistentFieldSfx = 0x30U;
constexpr std::uint16_t kIntroStage2MusicId = 17U;
constexpr std::uint16_t kTimerADacMusicId = 44U;
constexpr std::size_t kPlayableTableIds = 94U;

std::vector<std::int16_t> scripted_session(AudioResourceBank& bank,
                                           std::vector<AudioEvent>* events,
                                           std::vector<std::size_t>* sizes) {
    AudioMixer mixer(bank, true);
    GemsCommandLayer gems(mixer);
    CaptureSink sink;
    for (int frame = 0; frame < 40; ++frame) {
        if (frame == 0) gems.play_sfx(kPersistentFieldSfx);
        if (frame == 0) mixer.start(kFieldPersistent);
        if (frame == 1) mixer.pause_music(true);
        if (frame == 2) gems.play_sfx(kSelect);
        if (frame == 3) gems.stop_sfx(kSelect);
        if (frame == 10) mixer.pause_music(false);
        if (frame == 12) gems.play_music(kEnding);
        if (frame == 20) gems.attenuate(0x40U);
        gems.advance_frame(&sink);
    }
    if (events) *events = mixer.events();
    if (sizes) *sizes = sink.sizes;
    return sink.samples;
}

} // namespace

int main() {
    auto bank = make_bank();
    check(bank.error().empty(), "manifest loads: " + bank.error());
    check(bank.rows().size() == kPlayableTableIds,
          "all playable table ids render");
    for (const auto& [id, row] : bank.rows()) {
        check(bank.frame_count(id).has_value() &&
                  (id != kNodeMenu || (row.persistent &&
                   bank.frame_count(id).value_or(0U) > 599U * kAudioSampleRate)),
              "id " + std::to_string(id) + " resolves to the expected 44.1 kHz FLAC capture (" + row.alias + ")");
        check(!row.enum_name.empty() && row.enum_name != "-",
              "id " + std::to_string(id) + " has an enum name");
    }
    // Intro page 2 is a Timer-A-paced DAC sequence (ROM Z80 driver 0x02B9).
    check(bank.row(kIntroStage2MusicId) != nullptr &&
              bank.frame_count(kIntroStage2MusicId).has_value() &&
              bank.row(kTimerADacMusicId) != nullptr,
          "intro page 2 and the Timer-A DAC resource are mapped");
    {
        AudioMixer intro_stage2(bank, true);
        CaptureSink sink;
        intro_stage2.start(kIntroStage2MusicId);
        intro_stage2.advance_frame(&sink);
        check(intro_stage2.music_id() == kIntroStage2MusicId &&
                  std::any_of(sink.samples.begin(), sink.samples.end(),
                              [](const std::int16_t sample) {
                                  return sample != 0;
                              }),
              "intro page 2 renders nonzero DAC music PCM");
    }

    // Determinism and the 735-sample frame.
    std::vector<AudioEvent> events_a, events_b;
    std::vector<std::size_t> sizes;
    const auto run_a = scripted_session(bank, &events_a, &sizes);
    const auto run_b = scripted_session(bank, &events_b, nullptr);
    check(run_a.size() == 40U * kAudioSamplesPerFrame * 2U, "40 frames x 735 stereo samples");
    check(fnv(run_a) == fnv(run_b) && events_a == events_b, "identical PCM and op log on rerun");
    bool all_735 = !sizes.empty();
    for (const auto size : sizes) all_735 = all_735 && size == kAudioSamplesPerFrame;
    check(all_735, "every submit is exactly 735 frames");
    const std::vector<AudioEvent> expected_log{
        {0U, AudioOp::start, kPersistentFieldSfx}, {0U, AudioOp::start, kFieldPersistent},
        {2U, AudioOp::start, kSelect}, {3U, AudioOp::stop, kSelect},
        {12U, AudioOp::stop, kEnding}, {12U, AudioOp::start, kEnding},
        {20U, AudioOp::attenuate, 0x40U}};
    check(events_a == expected_log, "(frame, op, id) log matches the script");
    const auto check_frame = [&](std::size_t frame, bool silent, const char* message) {
        const auto begin = run_a.begin() + frame * 2U * kAudioSamplesPerFrame;
        const auto end = begin + 2U * kAudioSamplesPerFrame;
        const auto nonzero = std::find_if(begin, end, [](auto sample) { return sample != 0; });
        check(silent == (nonzero == end), message);
    };
    check_frame(1U, true, "held field music and SFX render exact silence");
    check_frame(2U, false, "shop menu sound plays while field audio is held");
    check_frame(10U, false, "held field voices resume after shop audio");

    // Null mode: no decode, same voice state and log as PCM mode.
    {
        AudioMixer pcm(bank, true), null(bank, false);
        NullAudioSink sink;
        CaptureSink capture;
        bool same = true;
        for (int frame = 0; frame < 30; ++frame) {
            if (frame == 1) { pcm.start(kSelect); null.start(kSelect); }
            if (frame == 2) { pcm.start(kEnding); null.start(kEnding); }
            if (frame == 12) { pcm.stop(kSelect); null.stop(kSelect); }
            pcm.advance_frame(&capture);
            null.advance_frame(&sink);
            same = same && pcm.playing(kSelect) == null.playing(kSelect) &&
                   pcm.position(kEnding) == null.position(kEnding);
        }
        check(same && pcm.events() == null.events(), "null sink advances like the PCM mixer");
        check(sink.frames() == 30U * kAudioSamplesPerFrame, "null sink counted 30 frames");
    }

    // Stop = key-off release ramp of 1323 samples (1.8 frames).
    {
        AudioMixer mixer(bank, false);
        NullAudioSink sink;
        mixer.start(kSelect);
        for (int i = 0; i < 5; ++i) mixer.advance_frame(&sink);
        mixer.stop(kSelect);
        check(mixer.playing(kSelect), "voice still sounding at the stop frame");
        mixer.advance_frame(&sink);
        check(mixer.playing(kSelect), "release continues into the next frame");
        mixer.advance_frame(&sink);
        check(!mixer.playing(kSelect), "release ends within two frames");
    }
    // PCM release actually fades to silence.
    {
        AudioMixer mixer(bank, true);
        CaptureSink sink;
        mixer.start(kSelect);
        for (int i = 0; i < 3; ++i) mixer.advance_frame(&sink);
        mixer.stop(kSelect);
        mixer.advance_frame(&sink);
        mixer.advance_frame(&sink);
        mixer.advance_frame(&sink);
        bool silent_tail = true;
        for (std::size_t i = 5U * kAudioSamplesPerFrame * 2U; i < sink.samples.size(); ++i)
            silent_tail = silent_tail && sink.samples[i] == 0;
        check(silent_tail, "after the release ramp the output is silent");
    }

    // Explicit loop points and persistent field tracks both outlive their file.
    for (const auto id : {kEnding, kFieldPersistent}) {
        AudioMixer mixer(bank, false);
        NullAudioSink sink;
        const auto* row = bank.row(id);
        const auto length = bank.frame_count(id).value_or(0U);
        check(row != nullptr, "looping music has a manifest row");
        if (row == nullptr) continue;
        check(id != kFieldPersistent || (row->persistent && !row->loop_start && !row->loop_end),
              "FIELD_0A persists without an extracted loop boundary");
        const auto loop_start = row->loop_start.value_or(0U);
        const auto loop_end = row->loop_end.value_or(row->persistent ? length : 0U);
        check(loop_end > loop_start, "music has an effective repeat window");
        mixer.start(id);
        const auto frames = static_cast<int>(length / kAudioSamplesPerFrame) + 50;
        bool wrapped = false;
        std::uint64_t previous = 0U;
        for (int i = 0; i < frames; ++i) {
            mixer.advance_frame(&sink);
            const auto position = mixer.position(id).value_or(0U);
            wrapped = wrapped || position < previous;
            previous = position;
        }
        check(mixer.playing(id) && wrapped, "looping music outlives its file length");
        check(previous >= loop_start && previous < loop_end,
              "position stays inside the effective loop window");
    }

    // Voice stealing and retrigger.
    {
        AudioMixer mixer(bank, false);
        const std::uint16_t ids[] = {0x14, 0x15, 0x17, 0x18, 0x1C, 0x1D, 0x1E, 0x1F, 0x20};
        for (const auto id : ids) mixer.start(id);
        check(mixer.active_sfx_voices() == kAudioSfxVoices, "8 SFX voices");
        check(!mixer.playing(0x14U) && mixer.playing(0x20U), "9th SFX steals the oldest voice");
        mixer.start(0x20U);
        check(mixer.playing_voice_count(0x20U) == 1U && mixer.position(0x20U) == 0U,
              "same-id start retriggers one voice");
        mixer.start(kEnding);
        mixer.start(kMatrix);
        check(mixer.music_id() == kMatrix && !mixer.playing(kEnding), "one music slot");
        check(mixer.active_sfx_voices() == kAudioSfxVoices, "music does not take an SFX voice");
    }

    // 0x53126 fade: six 3-frame steps; a repeated request does not restart it.
    {
        AudioMixer mixer(bank, false);
        GemsCommandLayer gems(mixer);
        NullAudioSink sink;
        gems.play_music(kEnding);
        gems.advance_frame(&sink);           // frame 0 -> 1
        mixer.clear_events();
        for (int repeat = 0; repeat < 2; ++repeat) gems.fade_out();
        for (int i = 0; i < 25; ++i) {
            if (i == 4) gems.play_music(kMatrix);
            if (i == 5) gems.play_sfx(kSelect);
            gems.advance_frame(&sink);
        }
        const std::vector<AudioEvent> expected{
            {1U, AudioOp::attenuate, 0x14U}, {4U, AudioOp::attenuate, 0x28U},
            {7U, AudioOp::attenuate, 0x3CU}, {10U, AudioOp::attenuate, 0x50U},
            {13U, AudioOp::attenuate, 0x64U}, {16U, AudioOp::attenuate, 0x78U},
            {19U, AudioOp::stop_all, 0U}, {19U, AudioOp::attenuate, 0U},
            {19U, AudioOp::stop, kMatrix}, {19U, AudioOp::start, kMatrix},
            {19U, AudioOp::start, kSelect}};
        check(mixer.events() == expected, "fade timeline matches 0x53126");
        check(!gems.fading() && mixer.music_id() == kMatrix && mixer.attenuation() == 0U,
              "queued song starts at full volume after the fade");
    }

    // wait_frames queued behind a fade delays later commands by N frames
    // after the fade completes (host stand-in for ROM setup time).
    {
        AudioMixer mixer(bank, false);
        GemsCommandLayer gems(mixer);
        NullAudioSink sink;
        gems.fade_out();                      // frame 0
        gems.wait_frames(8U);
        gems.play_music(kMatrix);
        for (int i = 0; i < 30; ++i) gems.advance_frame(&sink);
        const auto& events = mixer.events();
        check(!events.empty() && events.back().op == AudioOp::start &&
                  events.back().id == kMatrix && events.back().frame == 18U + 8U,
              "wait_frames delays the queued song 8 frames past the fade");
    }

    // Enable gates FFFC08 (music) / FFFC0A (SFX); stop_all and attenuate are ungated.
    {
        AudioMixer mixer(bank, false);
        GemsCommandLayer gems(mixer);
        gems.set_sfx_enabled(false);
        gems.play_sfx(kSelect);
        gems.stop_sfx(kSelect);
        gems.play_music(kEnding);
        gems.set_music_enabled(false);
        gems.play_music(kMatrix);
        gems.stop_all();
        gems.attenuate(kGemsStartMenuDuck);
        const std::vector<AudioEvent> expected{
            {0U, AudioOp::stop, kEnding}, {0U, AudioOp::start, kEnding},
            {0U, AudioOp::stop_all, 0U}, {0U, AudioOp::attenuate, kGemsStartMenuDuck}};
        check(mixer.events() == expected, "FFFC08/FFFC0A gates");
    }

    // Attenuation: level >= 0x7F is silent; level 0 restores.
    {
        AudioMixer mixer(bank, true);
        CaptureSink sink;
        mixer.start(kSelect);
        mixer.attenuate(kAudioAttenuationSilent);
        for (int i = 0; i < 4; ++i) mixer.advance_frame(&sink);
        bool silent = true;
        for (const auto s : sink.samples) silent = silent && s == 0;
        check(silent, "full attenuation is silent");
        mixer.attenuate(0U);
        mixer.advance_frame(&sink);
        bool loud = false;
        for (std::size_t i = 4U * kAudioSamplesPerFrame * 2U; i < sink.samples.size(); ++i)
            loud = loud || sink.samples[i] != 0;
        check(loud, "level 0 restores output");
    }

    // 0x53126 tail: op 0x16 releases the song at level 0x78 and op 0x20
    // level 0 lands in the same frame. The release must render exactly as if
    // the level had stayed at 0x78 (no burst of the stopped song).
    {
        constexpr std::uint8_t kFadeEndLevel =
            static_cast<std::uint8_t>(kGemsFadeStep * kGemsFadeSteps);
        AudioMixer restored(bank, true), held(bank, true);
        CaptureSink restored_sink, held_sink;
        for (auto* mixer : {&restored, &held}) {
            mixer->start(kEnding);
            mixer->attenuate(kFadeEndLevel);
        }
        for (int i = 0; i < 10; ++i) {
            restored.advance_frame(&restored_sink);
            held.advance_frame(&held_sink);
        }
        restored.stop_all();
        restored.attenuate(0U);
        held.stop_all();
        for (int i = 0; i < 3; ++i) {
            restored.advance_frame(&restored_sink);
            held.advance_frame(&held_sink);
        }
        bool any_tail = false;
        for (std::size_t i = 10U * kAudioSamplesPerFrame * 2U;
             i < held_sink.samples.size(); ++i)
            any_tail = any_tail || held_sink.samples[i] != 0;
        check(any_tail, "the faded release tail is audible at level 0x78");
        check(restored_sink.samples == held_sink.samples,
              "level 0 after op 0x16 does not raise the released tail");
    }

    {
        const auto path = std::filesystem::temp_directory_path() / "srx_audio_mixer_test.wav";
        {
            AudioMixer mixer(bank, true);
            WavAudioSink wav(path);
            check(wav.ok(), "WAV sink opens");
            mixer.start(kSelect);
            for (int i = 0; i < 10; ++i) mixer.advance_frame(&wav);
        }
        check(std::filesystem::file_size(path) == 44U + 10U * kAudioSamplesPerFrame * 4U,
              "WAV holds a 44-byte header and 10 x 735 stereo frames");
        {
            std::ifstream file(path, std::ios::binary);
            char riff[4] = {};
            file.read(riff, 4);
            check(std::string(riff, 4) == "RIFF", "WAV RIFF header");
        }
        std::filesystem::remove(path);
    }

    // Playtest #35: host PCM queue keeps short writes in order, never
    // duplicates, and only drops the oldest whole frames past its cap.
    {
        using shadowrun::ghidra_conversion::qt_runtime::PcmQueue;
        PcmQueue queue(64U, 4U);
        std::vector<char> out;
        char in[40];
        for (int i = 0; i < 40; ++i) in[i] = static_cast<char>(i);
        queue.push(in, 40U);
        // Device accepts only 6 bytes per call, 10 bytes this frame.
        auto accept6 = [&](const char* d, std::size_t n) {
            const auto k = std::min<std::size_t>(n, 6U);
            out.insert(out.end(), d, d + k);
            return static_cast<long long>(k);
        };
        check(queue.flush(10U, accept6) == 6U, "PCM queue stops on a short write");
        check(queue.pending_bytes() == 34U, "PCM queue keeps the unwritten remainder");
        queue.flush(1000U, [&](const char* d, std::size_t n) {
            out.insert(out.end(), d, d + n);
            return static_cast<long long>(n);
        });
        bool ordered = out.size() == 40U;
        for (std::size_t i = 0; ordered && i < out.size(); ++i) ordered = out[i] == static_cast<char>(i);
        check(ordered, "PCM queue delivers every sample once, in order");
        queue.push(in, 40U);
        queue.push(in, 40U);
        check(queue.pending_bytes() == 64U && queue.dropped_bytes() == 16U,
              "PCM queue drops only the oldest whole frames past its cap");
        check(queue.flush(0U, accept6) == 0U, "PCM queue writes nothing with no device space");
    }

    // Model the production source-frame scheduler and bounded PCM queue with
    // a real-time sink that consumes one 735-sample frame every 1/60 second.
    // The 144-frame window is the verified Start-skip-to-field-visible
    // timeline; the 100 ms host pause exercises a delayed Qt timer callback.
    {
        using shadowrun::ghidra_conversion::consume_host_frames;
        using shadowrun::ghidra_conversion::kHostFrameNanoseconds;
        constexpr std::size_t kBytesPerGameAudioFrame =
            kAudioSamplesPerFrame * 4U;
        constexpr std::size_t kDeviceBufferFrames = 4U;
        constexpr std::size_t kPcmQueueFrames = 8U;
        constexpr std::uint32_t kStartSkipVisibleFrame = 144U;
        constexpr std::uint32_t kFieldSongStartFrame = 78U;
        constexpr std::uint32_t kHostPauseAfterSourceFrame = 70U;
        constexpr std::int64_t kHostTimerIntervalNanoseconds = 16'000'000LL;
        constexpr std::int64_t kSceneLoadPauseNanoseconds = 100'000'000LL;

        PcmQueue pcm_queue(kBytesPerGameAudioFrame * kPcmQueueFrames);
        std::deque<char> device_buffer;
        std::vector<std::uint32_t> heard_frames;
        std::int64_t source_deadline_ns = 0;
        std::int64_t elapsed_ns = 0;
        std::int64_t next_device_frame_ns = 0;
        std::uint32_t source_frame = 0U;
        std::size_t maximum_pending_frames = 0U;
        std::uint32_t maximum_source_frames_per_callback = 0U;
        bool injected_host_pause = false;

        const auto consume_device_frame = [&] {
            if (device_buffer.size() < kBytesPerGameAudioFrame) {
                return;
            }
            const auto frame_id = static_cast<std::uint8_t>(
                device_buffer.front());
            for (std::size_t byte = 0U;
                 byte < kBytesPerGameAudioFrame; ++byte) {
                device_buffer.pop_front();
            }
            heard_frames.push_back(frame_id);
        };
        const auto submit_source_frame = [&](const std::uint32_t frame_id) {
            const std::vector<char> pcm(
                kBytesPerGameAudioFrame,
                static_cast<char>(static_cast<std::uint8_t>(frame_id)));
            pcm_queue.push(pcm.data(), pcm.size());
            const auto free_bytes =
                kBytesPerGameAudioFrame * kDeviceBufferFrames -
                device_buffer.size();
            pcm_queue.flush(free_bytes, [&](const char* data,
                                            const std::size_t bytes) {
                device_buffer.insert(device_buffer.end(), data,
                                     data + bytes);
                return static_cast<long long>(bytes);
            });
            const auto pending_bytes =
                device_buffer.size() + pcm_queue.pending_bytes();
            const auto pending_frames =
                (pending_bytes + kBytesPerGameAudioFrame - 1U) /
                kBytesPerGameAudioFrame;
            maximum_pending_frames =
                std::max(maximum_pending_frames, pending_frames);
        };

        while (source_frame < kStartSkipVisibleFrame) {
            elapsed_ns += kHostTimerIntervalNanoseconds;
            if (!injected_host_pause &&
                source_frame >= kHostPauseAfterSourceFrame) {
                elapsed_ns += kSceneLoadPauseNanoseconds;
                injected_host_pause = true;
            }
            while (next_device_frame_ns <= elapsed_ns) {
                consume_device_frame();
                next_device_frame_ns += kHostFrameNanoseconds;
            }

            const auto due_frames = static_cast<std::uint32_t>(
                consume_host_frames(source_deadline_ns, elapsed_ns));
            maximum_source_frames_per_callback = std::max(
                maximum_source_frames_per_callback, due_frames);
            for (std::uint32_t frame = 0U;
                 frame < due_frames && source_frame < kStartSkipVisibleFrame;
                 ++frame, ++source_frame) {
                submit_source_frame(source_frame);
            }
        }

        // Continue beyond the field-visible boundary and drain every queued
        // frame, as the production loop keeps submitting after the handoff.
        const auto post_handoff_frames = 12U;
        for (std::uint32_t frame = 0U; frame < post_handoff_frames; ++frame) {
            elapsed_ns += kHostTimerIntervalNanoseconds;
            while (next_device_frame_ns <= elapsed_ns) {
                consume_device_frame();
                next_device_frame_ns += kHostFrameNanoseconds;
            }
            submit_source_frame(source_frame++);
        }
        while (!device_buffer.empty() || pcm_queue.pending_bytes() != 0U) {
            elapsed_ns += kHostFrameNanoseconds;
            consume_device_frame();
            const auto free_bytes =
                kBytesPerGameAudioFrame * kDeviceBufferFrames -
                device_buffer.size();
            pcm_queue.flush(free_bytes, [&](const char* data,
                                            const std::size_t bytes) {
                device_buffer.insert(device_buffer.end(), data,
                                     data + bytes);
                return static_cast<long long>(bytes);
            });
        }

        const auto dropped_frames = static_cast<std::uint64_t>(
            pcm_queue.dropped_bytes() / kBytesPerGameAudioFrame);
        const auto maximum_latency_ms = static_cast<std::uint32_t>(
            (maximum_pending_frames * 1000U + 59U) / 60U);
        std::cout << "start_skip_live_audio frames="
                  << kStartSkipVisibleFrame
                  << " song_start_frame=" << kFieldSongStartFrame
                  << " host_pause_ms=100 max_batch_frames="
                  << maximum_source_frames_per_callback
                  << " max_pending_frames=" << maximum_pending_frames
                  << " max_latency_ms=" << maximum_latency_ms
                  << " dropped_frames=" << dropped_frames << '\n';
        check(maximum_pending_frames <= kDeviceBufferFrames,
              "Start-skip live audio latency exceeds the four-frame device buffer");
        check(dropped_frames == 0U,
              "Start-skip live audio dropped PCM frames");
        bool audio_frames_ordered =
            heard_frames.size() == source_frame;
        for (std::size_t index = 0U;
             audio_frames_ordered && index < heard_frames.size(); ++index) {
            audio_frames_ordered = heard_frames[index] == index;
        }
        check(audio_frames_ordered,
              "Start-skip live audio preserves every PCM frame in order");
    }

    // Op 0x16 (0x52FA0) must silence what the listener hears, not only the
    // mixer. Model the live QtAudioSink path (PcmQueue in front of a device
    // that buffers PCM ahead of playback) with a backend that ignored the
    // four-frame setBufferSize() hint and holds two seconds, then skip the
    // 60 s intro page 3 song with the ROM's 0x53126 fade. Nothing rendered
    // before the stop may reach the speaker after it.
    {
        constexpr std::uint16_t kIntroPage3MusicId = 0x12U; // MusicId.INTRO_PAGE_3
        constexpr std::size_t kFrameBytes = kAudioSamplesPerFrame * 4U;
        constexpr std::size_t kLargeDeviceBufferFrames = 120U; // 2 s
        constexpr std::size_t kPcmQueueFrames = 8U;            // QtAudioSink cap
        constexpr int kIntroFramesBeforeSkip = 300;

        class BufferedDeviceSink final : public AudioSink {
        public:
            void submit(const std::int16_t* stereo, std::size_t frames) override {
                tags.push_back(next_frame++);
                queue.push(reinterpret_cast<const char*>(stereo), frames * 4U);
                const auto free_frames = kLargeDeviceBufferFrames - device.size();
                queue.flush(free_frames * kFrameBytes,
                            [this](const char* data, std::size_t n) {
                                for (std::size_t at = 0U; at < n; at += kFrameBytes) {
                                    std::int32_t peak = 0;
                                    const auto* pcm = reinterpret_cast<const std::int16_t*>(data + at);
                                    for (std::size_t i = 0U; i < kAudioSamplesPerFrame * 2U; ++i) {
                                        peak = std::max<std::int32_t>(peak, std::abs(static_cast<std::int32_t>(pcm[i])));
                                    }
                                    device.push_back({tags.front(), peak});
                                    tags.pop_front();
                                }
                                return static_cast<long long>(n);
                            });
            }
            void discard_queued() override {
                queue.clear();
                tags.clear();
                device.clear();
            }
            // The speaker plays one buffered frame per game frame.
            std::optional<std::pair<std::uint64_t, std::int32_t>> play_one() {
                if (device.empty()) return std::nullopt;
                auto frame = device.front();
                device.pop_front();
                return frame;
            }
            PcmQueue queue{kFrameBytes * kPcmQueueFrames, 4U};
            std::deque<std::uint64_t> tags;
            std::deque<std::pair<std::uint64_t, std::int32_t>> device;
            std::uint64_t next_frame = 0U;
        };

        AudioMixer mixer(bank, true);
        GemsCommandLayer gems(mixer);
        BufferedDeviceSink sink;
        gems.play_music(kIntroPage3MusicId);
        // A host stall lets the backend absorb a burst of catch-up frames
        // before the speaker starts draining at real time.
        for (int frame = 0; frame < kIntroFramesBeforeSkip; ++frame) {
            gems.advance_frame(&sink);
            if (frame >= static_cast<int>(kLargeDeviceBufferFrames)) {
                (void)sink.play_one();
            }
        }
        check(sink.device.size() > kPcmQueueFrames,
              "buffered-device model holds intro PCM ahead of the speaker");
        gems.fade_out(); // ROM 0x53126 on Start
        std::optional<std::uint64_t> stop_frame;
        std::vector<std::pair<std::uint64_t, std::int32_t>> heard_after_stop;
        for (int frame = 0; frame < 120; ++frame) {
            const auto before = mixer.events().size();
            const bool stopped = stop_frame.has_value();
            gems.advance_frame(&sink);
            // The speaker drains this game frame's slot; the op 0x16 that
            // follows the render takes effect from the next game frame on.
            const auto played = sink.play_one();
            if (stopped && played) heard_after_stop.push_back(*played);
            for (auto i = before; i < mixer.events().size() && !stop_frame; ++i) {
                if (mixer.events()[i].op == AudioOp::stop_all) {
                    stop_frame = sink.next_frame;
                }
            }
        }
        check(stop_frame.has_value(), "0x53126 fade issued op 0x16");
        check(!mixer.playing(kIntroPage3MusicId),
              "intro page 3 voice is released by the fade's op 0x16");
        bool no_pre_stop_pcm = true;
        std::int32_t loudest_after_tail = 0;
        for (const auto& [frame, peak] : heard_after_stop) {
            if (frame < *stop_frame) no_pre_stop_pcm = false;
            if (frame >= *stop_frame + 2U) loudest_after_tail = std::max(loudest_after_tail, peak);
        }
        check(no_pre_stop_pcm,
              "intro PCM buffered before op 0x16 kept playing after the stop");
        check(loudest_after_tail == 0,
              "speaker output is silent once the op 0x16 release tail ends");
    }

    if (failures != 0) {
        std::cerr << failures << " audio mixer check(s) failed\n";
        return 1;
    }
    std::cout << "audio mixer tests passed\n";
    return 0;
}
