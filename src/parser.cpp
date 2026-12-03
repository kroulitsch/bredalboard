#include <parser.hh>

#include <string>
#include <cctype>
#include <cstddef>
#include <fstream>
#include <stdexcept>

std::string trim(const std::string& s) {
    std::size_t start = 0;
    while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start]))) {
        ++start;
    }
    std::size_t end = s.size();
    while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) {
        --end;
    }
    return s.substr(start, end - start);
}

std::string strip_comment(const std::string& s) {
    const std::size_t pos = s.find('#');
    return (pos == std::string::npos) ? s : s.substr(0, pos);
}

bool starts_with(const std::string& s, const std::string& prefix) {
    return s.size() >= prefix.size() && s.compare(0, prefix.size(), prefix) == 0;
}

void load_bred_file(const std::string& filepath) {
    std::ifstream file(filepath);
    if (!file.is_open()) {
        throw std::runtime_error("Cannot open .bred file: " + filepath);
    }

    enum State {Top, InBoard, InPedal, InComponents, InNodes, InConnections, InRouting};

    State state = Top;

    std::string raw_line;
    int line_num = 0;

    while (std::getline(file, raw_line)) {
        line_num++;
        const std::string line = trim(strip_comment(raw_line));
        if (line.empty()) continue;

        if (starts_with(line, "@board ")) {
            state = State::InBoard;
            continue;
        }
        if (line == "/board") {
            state = State::Top;
            continue;
        }

        if (starts_with(line, "@pedal ")) {
            state = State::InPedal;
            continue;
        }
        if (line == "pedal") {
            state = State::InBoard;
            continue;
        }

        if (line == "@components") {
            state = State::InComponents;
            continue;
        }
        if (line == "/components") {
            state = State::InPedal;
            continue;
        }

        if (line == "@nodes") {
            state = State::InNodes;
            continue;
        }
        if (line == "/nodes") {
            state = State::InPedal;
            continue;
        }

        if (line == "@connections") {
            state = State::InConnections;
            continue;
        }
        if (line == "/connections") {
            state = State::InPedal;
            continue;
        }

        if (line == "@routing") {
            state = State::InRouting;
            continue;
        }
        if (line == "/routing") {
            state = State::InBoard;
            continue;
        }

        switch(state) {
            case State::InBoard: {
                break;
            }

            case State::InPedal: {
                break;
            }

            case State::InComponents: {
                break;
            }

            case State::InNodes: {
                break;
            }

            case State::InConnections: {
                break;
            }

            case State::InRouting: {
                break;
            }

            default: {
                break;
            }
        }

        
    }
}