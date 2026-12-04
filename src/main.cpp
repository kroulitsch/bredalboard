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

    Pedalboard board = load_bred_file("examples/tube_screamer.bred");
    board.set_pot("TS808.DRIVE", 0.5);
    board.set_pot("TS808.TONE", 0.5);
    board.set_pot("TS808.LEVEL", 0.7);

    AudioBuffer output;
    process_buffer(board, board, input, output, 64, [&](double progress) {
        if (progress > 0.5 && board.get_pedal("TS808") && !board.get_pedal("TS808")->enabled) {
            board.toggle("TS808");
        }
    });

    if (!save_wav_mono("soundfiles/output.wav", output)) {
        return 1;
    }

    std::cout << "Processed " << output.samples.size() << " frames -> soundfiles/output.wav\n";
    return 0;
}