#define DR_WAV_IMPLEMENTATION
#include <dr_wav.h>

#include <components.hh>
#include <asio.hh>

#include <cmath>
#include <iostream>
#include <vector>

int main() {
    const char* in_path = "soundfiles/input.wav";
    const char* out_path = "soundfiles/output.wav";

    unsigned int channels = 0;
    unsigned int sample_rate = 0;
    drwav_uint64 total_frames = 0;

    float* raw_samples = drwav_open_file_and_read_pcm_frames_f32(
        in_path, &channels, &sample_rate, &total_frames, nullptr);

    if (raw_samples == nullptr) {
        std::cerr << "Could not load " << in_path << '\n';
        return 1;
    }

    std::vector<float> mono_in(total_frames, 0.0f);
    for (drwav_uint64 i = 0; i < total_frames; ++i) {
        if (channels == 1) {
            mono_in[i] = raw_samples[i];
        } else {
            float sum = 0.0f;
            for (unsigned int ch = 0; ch < channels; ++ch) {
                sum += raw_samples[i * channels + ch];
            }
            mono_in[i] = sum / static_cast<float>(channels);
        }
    }
    drwav_free(raw_samples, nullptr);

    OpAmp opamp(20.0, 1.0);

    Resistor r(1000.0);
    Capacitor c(47e-9);
    ParallelAdaptor passive_tree(r, c);
    Diode diode(passive_tree, 0.25);

    Stage rat(opamp, opamp, diode);
    rat.set_sample_rate(static_cast<double>(sample_rate));

    std::vector<float> output(total_frames, 0.0f);
    process_block(rat, c, mono_in.data(), output.data(), static_cast<int>(total_frames));

    drwav_data_format format;
    format.container = drwav_container_riff;
    format.format = DR_WAVE_FORMAT_IEEE_FLOAT;
    format.channels = 1;
    format.sampleRate = sample_rate;
    format.bitsPerSample = 32;

    drwav wav_out;
    if (!drwav_init_file_write(&wav_out, out_path, &format, nullptr)) {
        std::cerr << "Could not open " << out_path << " for write\n";
        return 1;
    }

    drwav_write_pcm_frames(&wav_out, total_frames, output.data());
    drwav_uninit(&wav_out);

    std::cout << "Processed " << total_frames << " frames -> " << out_path << '\n';

    double max_diff = 0.0;
    for (drwav_uint64 i = 0; i < total_frames; ++i) {
        const double diff = std::abs(static_cast<double>(output[i]) - mono_in[i]);
        if (diff > max_diff) {
            max_diff = diff;
        }
    }
    std::cout << "max_diff: " << max_diff << '\n';

    return 0;
}