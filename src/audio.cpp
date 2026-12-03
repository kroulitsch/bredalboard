#ifndef BREDALBOARD_AUDIO_HH
#define BREDALBOARD_AUDIO_HH

#define DR_WAV_IMPLEMENTATION
#include <dr_wav.h>

#include <audio.hh>

#include <algorithm>
#include <functional>
#include <iostream>
#include <string>
#include <vector>

bool load_wav_mono(const std::string& path, AudioBuffer& out) {
    unsigned int channels = 0;
    unsigned int sample_rate = 0;
    drwav_uint64 total_frames = 0;

    float* raw = drwav_open_file_and_read_pcm_frames_f32(
        path.c_str(), &channels, &sample_rate, &total_frames, nullptr);

    if (raw == nullptr) {
        std::cerr << "Could not load " << path << '\n';
        return false;
    }

    out.sample_rate = sample_rate;
    out.samples.resize(total_frames, 0.0f);

    for (drwav_uint64 i = 0; i < total_frames; ++i) {
        if (channels == 1) {
            out.samples[i] = raw[i];
        } else {
            float sum = 0.0f;
            for (unsigned int ch = 0; ch < channels; ++ch) {
                sum += raw[i * channels + ch];
            }
            out.samples[i] = sum / static_cast<float>(channels);
        }
    }

    drwav_free(raw, nullptr);
    return true;
}

bool save_wav_mono(const std::string& path, const AudioBuffer& in) {
    drwav_data_format format;
    format.container = drwav_container_riff;
    format.format = DR_WAVE_FORMAT_IEEE_FLOAT;
    format.channels = 1;
    format.sampleRate = in.sample_rate;
    format.bitsPerSample = 32;

    drwav wav_out;
    if (!drwav_init_file_write(&wav_out, path.c_str(), &format, nullptr)) {
        std::cerr << "Could not open " << path << " for write\n";
        return false;
    }

    drwav_write_pcm_frames(&wav_out, in.samples.size(), in.samples.data());
    drwav_uninit(&wav_out);
    return true;
}

void process_block(WDF& circuit, const WDF& output_node, const float* input, float* output, int num_samples) {
    for (int i = 0; i < num_samples; ++i) {
        circuit.process_sample(static_cast<double>(input[i]));
        output[i] = static_cast<float>(output_node.get_voltage());
    }
}

void process_buffer(WDF& circuit, const WDF& output_node, const AudioBuffer& in, AudioBuffer& out,
    std::size_t block_size = 64, const std::function<void(double progress)>& on_block = nullptr) {
    out.sample_rate = in.sample_rate;
    out.samples.resize(in.samples.size(), 0.0f);
    circuit.set_sample_rate(static_cast<double>(in.sample_rate));

    const std::size_t total = in.samples.size();
    for (std::size_t offset = 0; offset < total; offset += block_size) {
        const std::size_t count = std::min(block_size, total - offset);
        if (on_block) {
            on_block(static_cast<double>(offset) / static_cast<double>(total));
            circuit.update();
        }
        process_block(circuit, output_node, in.samples.data() + offset, out.samples.data() + offset, static_cast<int>(count));
    }
}

double get_max_diff(AudioBuffer& input, AudioBuffer &output) {
    double max_diff = 0.0;
    for (std::size_t i = 0; i < output.samples.size(); ++i) {
        const double diff = std::abs(static_cast<double>(output.samples[i]) - input.samples[i]);
        if (diff > max_diff) {
            max_diff = diff;
        }
    }

    return max_diff;
}

#endif