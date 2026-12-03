#include <audio.hh>
#include <components.hh>

#include <iostream>

int main() {
    AudioBuffer input;
    if (!load_wav_mono("soundfiles/input.wav", input)) {
        return 1;
    }

    Potentiometer dist_pot(100000.0, 0.0, true);
    OpAmp opamp(dist_pot, 2000.0, 1.0);

    Resistor r1(1000.0);
    Capacitor c1(47e-9);
    ParallelAdaptor passive_tree(r1, c1);
    Diode diode(passive_tree, 0.25);

    Stage rat(opamp, opamp, diode);

    AudioBuffer output;
    process_buffer(rat, c1, input, output, 64, [&](double progress) {
        dist_pot.set_position(progress);
    });

    if (!save_wav_mono("soundfiles/output.wav", output)) {
        return 1;
    }

    std::cout << "Processed " << output.samples.size() << " frames -> soundfiles/output.wav\n";
    
    std::cout << "max_diff: " << get_max_diff(input, output) << '\n';

    return 0;
}