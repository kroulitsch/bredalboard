#ifndef BREDBOARD_LIVE_HH
#define BREDBOARD_LIVE_HH

#include <pedalboard.hh>
#include <miniaudio.h>

#include <atomic>
#include <array>
#include <string>
#include <stdexcept>
#include <cstring>

enum CmdType { SetPot, TogglePedal };

struct LiveCommand {
    CmdType type;
    char target[64];
    double value = 0.0;
};

template <size_t Capacity = 128>
class CommandQueue {
public:
    bool push(const LiveCommand& cmd) {
        const size_t w = write_idx.load(std::memory_order_relaxed);
        const size_t next = (w + 1) % Capacity;
        if (next == read_idx.load(std::memory_order_acquire)) return false;
        buffer[w] = cmd;
        write_idx.store(next, std::memory_order_release);
        return true;
    }

    bool pop(LiveCommand& out) {
        const size_t r = read_idx.load(std::memory_order_relaxed);
        if (r == write_idx.load(std::memory_order_acquire)) return false;
        out = buffer[r];
        read_idx.store((r + 1) % Capacity, std::memory_order_release);
        return true;
    }

private:
    std::array<LiveCommand, Capacity> buffer{};
    std::atomic<size_t> write_idx{0};
    std::atomic<size_t> read_idx{0};
};

class LiveEngine {
public:
    explicit LiveEngine(Pedalboard& board, ma_uint32 sample_rate = 44100, ma_uint32 period_frames = 512)
        : board_(board)
    {
        board_.set_sample_rate(static_cast<double>(sample_rate));
        board_.update();

        ma_device_config cfg = ma_device_config_init(ma_device_type_duplex);
        cfg.sampleRate = sample_rate;
        cfg.periodSizeInFrames = period_frames;
        cfg.capture.format = ma_format_f32;
        cfg.capture.channels = 1;
        cfg.playback.format = ma_format_f32;
        cfg.playback.channels = 2;
        cfg.dataCallback = &LiveEngine::audio_callback;
        cfg.pUserData = this;

        if (ma_device_init(nullptr, &cfg, &device_) != MA_SUCCESS) {
            throw std::runtime_error("Failed to initialize audio device (duplex)");
        }
    }

    ~LiveEngine() {
        stop();
        ma_device_uninit(&device_);
    }

    void start() {
        if (!running_ && ma_device_start(&device_) != MA_SUCCESS) {
            throw std::runtime_error("Failed to start audio device");
        }
        running_ = true;
    }

    void stop() {
        if (running_) {
            ma_device_stop(&device_);
            running_ = false;
        }
    }

    void set_pot(const std::string& id, double val) {
        LiveCommand cmd{CmdType::SetPot, {}, val};
        std::strncpy(cmd.target, id.c_str(), sizeof(cmd.target) - 1);
        queue_.push(cmd);
    }

    void toggle_pedal(const std::string& name) {
        LiveCommand cmd{CmdType::TogglePedal, {}, 0.0};
        std::strncpy(cmd.target, name.c_str(), sizeof(cmd.target) - 1);
        queue_.push(cmd);
    }

    float get_peak_level() const {
        return peak_out_.load(std::memory_order_relaxed);
    }

    private:
        Pedalboard& board_;
        ma_device device_{};
        CommandQueue<128> queue_;
        std::atomic<float> peak_out_{0.0f};
        bool running_ = false;

        static void audio_callback(ma_device* dev, void* pOutput, const void* pInput, ma_uint32 frameCount) {
            auto* self = static_cast<LiveEngine*>(dev->pUserData);
            const auto* in = static_cast<const float*>(pInput);
            auto* out = static_cast<float*>(pOutput);

            if (!in || !out) return;

            LiveCommand cmd;
            while (self->queue_.pop(cmd)) {
                if (cmd.type == CmdType::SetPot) {
                    self->board_.set_pot(cmd.target, cmd.value);
                } else if (cmd.type == CmdType::TogglePedal) {
                    self->board_.toggle(cmd.target);
                }
            }

            float local_peak = 0.0f;
            for (ma_uint32 i = 0; i < frameCount; ++i) {
                self->board_.process_sample(static_cast<double>(in[i]));
                const float y = static_cast<float>(self->board_.get_voltage());
                out[2 * i] = y;
                out[2 * i + 1] = y;
                const float abs_y = (y < 0.0f) ? -y : y;
                if (abs_y > local_peak) local_peak = abs_y;
            }

            self->peak_out_.store(local_peak, std::memory_order_relaxed);
        }
};

void run_live_session(Pedalboard& board, const std::string& label = "", unsigned int sample_rate = 44100, unsigned int period_frames = 512);

#endif