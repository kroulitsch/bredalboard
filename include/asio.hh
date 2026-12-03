#ifndef BREDALBOARD_ASIO_HH
#define BREDALBOARD_ASIO_HH

#include <wdf.hh>

void process_block(WDF& circuit, const WDF& output_node, const float* input, float* output, int num_samples);

#endif