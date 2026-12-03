#include <asio.hh>

void process_block(WDF& circuit, const WDF& output_node, const float* input, float* output, int num_samples) {
    circuit.update();
    for (int i = 0; i < num_samples; ++i) {
        circuit.process_sample(static_cast<double>(input[i]));
        output[i] = static_cast<float>(output_node.get_voltage());
    }
}