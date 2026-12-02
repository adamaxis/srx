#pragma once

// Live output through QAudioSink (push mode). The LiveAudioSink core owns the
// queue and flush logic; this file only adapts QAudioSink. The output follows
// the host's default device: when the OS default changes (or the current
// device errors out, e.g. a headset is unplugged) it reopens on the new one.

#include "live_audio_sink.hpp"

namespace shadowrun::ghidra_conversion::qt_runtime {

class QtAudioSink final : public LiveAudioSink {
public:
    QtAudioSink();
};

} // namespace shadowrun::ghidra_conversion::qt_runtime
