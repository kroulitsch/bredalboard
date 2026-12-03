#include <asio.hh>

void process_block(WDF& circuit, const float* input, float* output, int num_samples) {
    for (int i = 0; i < num_samples; ++i) {
        circuit.set_incident(static_cast<double>(input[i]));
        output[i] = static_cast<float>(circuit.get_reflected());
    }
}