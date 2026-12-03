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

    load_bred_file("examples/ex1.bred");

    Potentiometer dist_pot(100000.0, 0.7, true);
    OpAmp opamp(dist_pot, 2000.0, 1.0);

    VoltageSource r1_src(1000.0);
    Capacitor c1(47e-9);
    ParallelAdaptor clip_branch(r1_src, c1);
    Diode diode(clip_branch, 0.25);
    Stage drive_stage(opamp, opamp, r1_src);
    Stage rat_clipper(drive_stage, r1_src, diode);

    Potentiometer filter_pot(100000.0, 0.3, true);
    Capacitor c_filter(3.3e-9);
    SeriesAdaptor rat_filter(filter_pot, c_filter);
    Stage rat(rat_clipper, c1, rat_filter);

    Pedal rat_pedal = create_pedal("RAT", rat, c_filter);

    Resistor r_damp(680.0);
    Inductor l_voicecoil(0.035);
    Capacitor c_cone(68e-9);
    SeriesAdaptor rl_branch(r_damp, l_voicecoil);
    SeriesAdaptor cab_sim(rl_branch, c_cone);

    Pedal cab_sim_box = create_pedal("CabSim", cab_sim, c_cone);

    Pedalboard board;
    board.add_pedal(rat_pedal, false);
    board.add_pedal(cab_sim_box, true);

    AudioBuffer output;
    process_buffer(board, board, input, output, 64, [&](double progress) {
        if (progress > 0.2 && board.get_pedal("RAT") && !board.get_pedal("RAT")->enabled) {
            board.toggle("RAT");
        }
    });

    if (!save_wav_mono("soundfiles/output.wav", output)) {
        return 1;
    }

    std::cout << "Processed " << output.samples.size() << " frames -> soundfiles/output.wav\n";
    return 0;
}