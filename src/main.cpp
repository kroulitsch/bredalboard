#define DR_WAV_IMPLEMENTATION
#include <dr_wav.h>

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

    std::vector<double> mono_in(total_frames, 0.0);
    for (drwav_uint64 i = 0; i < total_frames; ++i) {
        if (channels == 1) {
            mono_in[i] = static_cast<double>(raw_samples[i]);
        } else {
            double sum = 0.0;
            for (unsigned int ch = 0; ch < channels; ++ch) {
                sum += static_cast<double>(raw_samples[i * channels + ch]);
            }
            mono_in[i] = sum / static_cast<double>(channels);
        }
    }
    drwav_free(raw_samples, nullptr);

    const double R = 10000.0;
    const double C = 10e-9;
    const double fs = static_cast<double>(sample_rate);

    const double k = 2.0 * R * C * fs;
    const double b0 = k / (1.0 + k);
    const double b1 = -b0;
    const double a1 = (1.0 - k) / (1.0 + k);

    std::vector<float> output(total_frames, 0.0f);
    double x_prev = 0.0;
    double y_prev = 0.0;

    for (drwav_uint64 i = 0; i < total_frames; ++i) {
        const double x = mono_in[i];
        const double y = b0 * x + b1 * x_prev - a1 * y_prev;
        x_prev = x;
        y_prev = y;
        output[i] = static_cast<float>(y);
    }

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
    return 0;
}