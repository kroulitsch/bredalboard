#ifndef BREDALBOARD_ASIO_HH
#define BREDALBOARD_ASIO_HH

#include <wdf.hh>

#include <vector>
#include <functional>
#include <string>

struct AudioBuffer {
    std::vector<float> samples;
    unsigned int sample_rate = 44100;
};

bool load_wav_mono(const std::string& path, AudioBuffer& out);
bool save_wav_mono(const std::string& path, const AudioBuffer& in);

void process_block(WDF& circuit, const WDF& output_node, const float* input, float* output, int num_samples);
void process_buffer(WDF& circuit, const WDF& output_node, const AudioBuffer& in, AudioBuffer& out,
    std::size_t block_size = 64, const std::function<void(double progress)>& on_block = nullptr);

double get_max_diff(AudioBuffer& input, AudioBuffer &output);

#endif