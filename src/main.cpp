#include <audio.hh>
#include <components.hh>

#include <iostream>

int main() {
    AudioBuffer input;
    if (!load_wav_mono("soundfiles/input.wav", input)) {
        return 1;
    }

    OpAmp opamp1(15.0, 1.0);
    Resistor r1(1000.0);
    Capacitor c1(100e-9);
    ParallelAdaptor branch1(r1, c1);
    Diode clip1(branch1, 0.25);
    Stage stage1(opamp1, opamp1, clip1);

    OpAmp opamp2(12.0, 1.0);
    Resistor r2(1000.0);
    Capacitor c2(47e-9);
    ParallelAdaptor branch2(r2, c2);
    Diode clip2(branch2, 0.25);
    Stage stage2(opamp2, opamp2, clip2);

    Potentiometer tone_pot(100000.0, 0.4, true);
    Capacitor c_tone(10e-9);
    SeriesAdaptor tone_filter(tone_pot, c_tone);

    Stage muff_drive(stage1, c1, stage2);
    Stage big_muff(muff_drive, c2, tone_filter);

    AudioBuffer output;
    process_buffer(big_muff, c_tone, input, output);

    if (!save_wav_mono("soundfiles/output.wav", output)) {
        return 1;
    }

    std::cout << "Processed " << output.samples.size() << " frames -> soundfiles/output.wav\n";

    std::cout << "max_diff: " << get_max_diff(input, output) << '\n';

    return 0;
}