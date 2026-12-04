#include <pedalboard.hh>
#include <parser.hh>
#include <live.hh>

#include <iostream>

int main(int argc, char *argv[]) {
    try {
        const std::string bred_path = (argc > 1) ? argv[1] : "examples/tube_screamer.bred";
        Pedalboard board = load_bred_file(bred_path);

        run_live_session(board, bred_path);
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }

    return 0;
}