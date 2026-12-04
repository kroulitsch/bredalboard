#include <live.hh>

#define MINIAUDIO_IMPLEMENTATION
#include <miniaudio.h>

#include <fcntl.h>
#include <thread>
#include <chrono>
#include <termios.h>
#include <unistd.h>
#include <iostream>
#include <iomanip>
#include <vector>
#include <string>
#include <algorithm>

struct TerminalRawMode {
    termios orig{};
    int orig_flags = 0;

    TerminalRawMode() {
        tcgetattr(STDIN_FILENO, &orig);
        termios raw = orig;
        raw.c_lflag &= ~(ICANON | ECHO);
        tcsetattr(STDIN_FILENO, TCSANOW, &raw);
        orig_flags = fcntl(STDIN_FILENO, F_GETFL, 0);
        fcntl(STDIN_FILENO, F_SETFL, orig_flags | O_NONBLOCK);
    }

    ~TerminalRawMode() {
        tcsetattr(STDIN_FILENO, TCSANOW, &orig);
        fcntl(STDIN_FILENO, F_SETFL, orig_flags);
    }
};

struct PedalState {
    std::string name;
    bool enabled;
};

void run_live_session(Pedalboard& board, const std::string& label, unsigned int sample_rate, unsigned int period_frames) {
    std::vector<PedalState> pedal_states;
    for (const auto& p : board.get_pedals()) {
        pedal_states.push_back({p.name, p.enabled});
    }

    auto pots = board.get_pot_list();
    std::sort(pots.begin(), pots.end());
    size_t selected_pot = 0;

    LiveEngine engine(board, sample_rate, period_frames);
    engine.start();

    TerminalRawMode raw_term;
    bool running = true;

    std::cout << "\033[2J\033[H";

    while (running) {
        char ch = 0;
        while (read(STDIN_FILENO, &ch, 1) > 0) {
            if (ch == 'x' || ch == 'q') {
                running = false;
            } else if (ch >= '1' && ch <= '9') {
                const size_t idx = static_cast<size_t>(ch - '1');
                if (idx < pedal_states.size()) {
                    pedal_states[idx].enabled = !pedal_states[idx].enabled;
                    engine.toggle_pedal(pedal_states[idx].name);
                }
            } else if (ch == 'w' && !pots.empty()) {
                selected_pot = (selected_pot == 0) ? pots.size() - 1 : selected_pot - 1;
            } else if (ch == 's' && !pots.empty()) {
                selected_pot = (selected_pot + 1) % pots.size();
            } else if (ch == 'd' && !pots.empty()) {
                pots[selected_pot].second = std::clamp(pots[selected_pot].second + 0.05, 0.01, 0.99);
                engine.set_pot(pots[selected_pot].first, pots[selected_pot].second);
            } else if (ch == 'a' && !pots.empty()) {
                pots[selected_pot].second = std::clamp(pots[selected_pot].second - 0.05, 0.01, 0.99);
                engine.set_pot(pots[selected_pot].first, pots[selected_pot].second);
            }
        }

        const float peak = engine.get_peak_level();
        const int bars = std::min(30, static_cast<int>(peak * 30.0f));

        std::cout << "\033[H";
        std::cout << "=== BREDALBOARD LIVE ===" << (label.empty() ? "" : "  [" + label + "]") << "\n\n";

        std::cout << "PEDALS (press 1-" << pedal_states.size() << " to toggle):\n";
        for (size_t i = 0; i < pedal_states.size(); ++i) {
            std::cout << "  [" << (i + 1) << "] " << std::left << std::setw(18) << pedal_states[i].name
                << (pedal_states[i].enabled ? "\033[32m[ ON ]  \033[0m" : "\033[90m[BYPASS]\033[0m")
                << "\033[K\n";
        }

        std::cout << "\nCONTROLS (W/S select, A/D adjust):\n";
        for (size_t i = 0; i < pots.size(); ++i) {
            const int p_bars = static_cast<int>(pots[i].second * 20.0);
            std::cout << (i == selected_pot ? "  > " : "    ")
                      << std::left << std::setw(20) << pots[i].first << " "
                      << std::fixed << std::setprecision(2) << pots[i].second << "  "
                      << "[" << std::string(p_bars, '=') << std::string(20 - p_bars, ' ') << "]\n";
        }

        std::cout << "\nOUTPUT LEVEL:\n";
        std::cout << "  [" << std::string(bars, '#') << std::string(30 - bars, ' ') << "] "
                  << (peak >= 0.98f ? "\033[31mCLIP!\033[0m" : "     ") << "\n\n";
        std::cout << "[Q / X] Quit\n" << std::flush;

        std::this_thread::sleep_for(std::chrono::milliseconds(30));
    }

    engine.stop();
}