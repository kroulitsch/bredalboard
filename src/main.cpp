#include <audio.hh>
#include <components.hh>
#include <pedalboard.hh>
#include <parser.hh>

#include <iostream>

int main() {
    AudioBuffer input;
    if (!load_wav_mono("soundfiles/input.wav", input)) {
        return 1;
    }

    Pedalboard board = load_bred_file("examples/ex2.bred");
    board.set_pot("RAT.p_dist", 0.9);
    board.set_pot("RAT.p_filter", 0.35);

    AudioBuffer output;
    process_buffer(board, board, input, output, 64, [&](double progress) {
        if (progress > 0.5 && board.get_pedal("RAT") && !board.get_pedal("RAT")->enabled) {
            board.toggle("RAT");
        }
    });

    if (!save_wav_mono("soundfiles/output.wav", output)) {
        return 1;
    }

    std::cout << "Processed " << output.samples.size() << " frames -> soundfiles/output.wav\n";
    return 0;
}