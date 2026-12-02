#include "qt_audio_sink.hpp"

#include <QAudioDevice>
#include <QAudioFormat>
#include <QAudioSink>
#include <QByteArray>
#include <QIODevice>
#include <QMediaDevices>
#include <QObject>

#include <atomic>
#include <memory>

namespace shadowrun::ghidra_conversion::qt_runtime {
namespace {

class QtAudioOutputDevice final : public AudioOutputDevice {
public:
    QtAudioOutputDevice() : devices_(std::make_unique<QMediaDevices>()) {
        QObject::connect(devices_.get(), &QMediaDevices::audioOutputsChanged,
                         [this] { outputs_changed_.store(true); });
    }
    ~QtAudioOutputDevice() override { close(); }

    bool open_default() override {
        const auto device = QMediaDevices::defaultAudioOutput();
        if (device.isNull()) {
            return false;
        }
        QAudioFormat format;
        format.setSampleRate(static_cast<int>(kAudioSampleRate));
        format.setChannelCount(2);
        format.setSampleFormat(QAudioFormat::Int16);
        if (!device.isFormatSupported(format)) {
            return false;
        }
        sink_ = std::make_unique<QAudioSink>(device, format);
        sink_->setBufferSize(static_cast<qsizetype>(kLiveOutputBufferBytes));
        io_ = sink_->start();
        device_id_ = device.id();
        return io_ != nullptr;
    }

    void close() override {
        // QAudioSink::stop() lets the backend drain its short buffer in the
        // background; it does not join the render thread.
        if (sink_) {
            sink_->stop();
        }
        io_ = nullptr;
        sink_.reset();
        device_id_.clear();
    }

    bool is_open() const override { return io_ != nullptr; }

    bool needs_reopen() override {
        const bool changed = outputs_changed_.exchange(false);
        const bool failed = sink_ != nullptr &&
                            (sink_->error() == QAudio::OpenError ||
                             sink_->error() == QAudio::IOError ||
                             sink_->error() == QAudio::FatalError);
        if (!changed && !failed) {
            return false;
        }
        // Device list changed but the default output did not.
        return failed || io_ == nullptr ||
               QMediaDevices::defaultAudioOutput().id() != device_id_;
    }

    std::int64_t bytes_free() const override {
        return sink_ ? static_cast<std::int64_t>(sink_->bytesFree()) : 0;
    }

    std::int64_t write(const char* data, const std::size_t bytes) override {
        return io_ ? static_cast<std::int64_t>(
                         io_->write(data, static_cast<qint64>(bytes)))
                   : -1;
    }

    std::int64_t buffer_bytes() const override {
        return sink_ ? static_cast<std::int64_t>(sink_->bufferSize()) : 0;
    }

    std::string id() const override { return device_id_.toStdString(); }

private:
    std::unique_ptr<QMediaDevices> devices_;
    std::atomic<bool> outputs_changed_{false};
    QByteArray device_id_;
    std::unique_ptr<QAudioSink> sink_;
    QIODevice* io_ = nullptr;
};

} // namespace

QtAudioSink::QtAudioSink()
    : LiveAudioSink(std::make_unique<QtAudioOutputDevice>()) {}

} // namespace shadowrun::ghidra_conversion::qt_runtime
