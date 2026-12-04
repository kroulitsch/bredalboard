#include <parser.hh>

#include <string>
#include <cctype>
#include <fstream>
#include <stdexcept>
#include <sstream>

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

double parse_si_value(const std::string& raw, const std::string& filepath, int line_num) {
    std::string s = trim(raw);
    if (s.empty()) {
        throw std::runtime_error(filepath + ":" + std::to_string(line_num) + ": empty numeric value");
    }

    double mult = 1.0;
    const char last = s.back();
    if (std::isalpha(static_cast<unsigned char>(last))) {
        switch (last) {
            case 'k': mult = 1e3; break;
            case 'M': mult = 1e6; break;
            case 'm': mult = 1e-3; break;
            case 'u': mult = 1e-6; break;
            case 'n': mult = 1e-9; break;
            case 'p': mult = 1e-12; break;
            default:
                throw std::runtime_error(filepath + ":" + std::to_string(line_num) + ": unknown SI unit '" + std::string(1, last) + "'");
        }
        s.pop_back();
    }

    try {
        return std::stod(s) * mult;
    } catch (...) {
        throw std::runtime_error(filepath + ":" + std::to_string(line_num) + ": invalid number '" + raw + "'");
    }
}

bool parse_bool(const std::string& raw, const std::string& filepath, int line_num) {
    const std::string s = trim(raw);
    if (s == "true" || s == "1") return true;
    if (s == "false" || s == "0") return false;
    throw std::runtime_error(filepath + ":" + std::to_string(line_num) + ": invalid boolean '" + raw + "'");
}

void compile_pedal(Pedalboard& board, const PedalSpec& spec, const std::string& filepath) {

    std::unordered_map<std::string, InstantiatedComp> comps;

    for (const auto& comp : spec.components) {
        WDF* created = nullptr;

        if (comp.type == "Resistor") {
            const double R = parse_si_value(comp.props.at("R"), filepath, 0);
            created = &board.create_node<Resistor>(R);
        } else if (comp.type == "Capacitor") {
            const double C = parse_si_value(comp.props.at("C"), filepath, 0);
            created = &board.create_node<Capacitor>(C);
        } else if (comp.type == "Inductor") {
            const double L = parse_si_value(comp.props.at("L"), filepath, 0);
            created = &board.create_node<Inductor>(L);
        } else if (comp.type == "Potentiometer") {
            const double R_max = parse_si_value(comp.props.at("R_max"), filepath, 0);
            const double pos = comp.props.count("pos") ? std::stod(comp.props.at("pos")) : 0.5;
            const bool is_log = comp.props.count("is_log") ? parse_bool(comp.props.at("is_log"), filepath, 0) : false;

            auto& pot = board.create_node<Potentiometer>(R_max, pos, is_log);
            created = &pot;
            board.register_pot(spec.name + "." + comp.id, &pot);
        } else if (comp.type == "VoltageSource") {
            const double R = parse_si_value(comp.props.at("R"), filepath, 0);
            created = &board.create_node<VoltageSource>(R);
        } else if (comp.type == "Diode") {
            const double threshold = comp.props.count("threshold") ? std::stod(comp.props.at("threshold")) : 0.7;
            created = &board.create_node<Diode>(threshold);
        } else if (comp.type == "OpAmp") {
            const double R_in = comp.props.count("R_in") ? parse_si_value(comp.props.at("R_in"), filepath, 0) : 1000.0;
            const double rail = comp.props.count("rail") ? std::stod(comp.props.at("rail")) : 1.0;
            created = &board.create_node<OpAmp>(1.0, rail, R_in);
        } else {
            throw std::runtime_error(filepath + ": unknown component type '" + comp.type + "'");
        }

        comps[comp.id] = {&comp, created};
    }

    NodeUnion nu;
    nu.add("GND");
    nu.add("IN");
    nu.add("OUT");
    for (const auto& n : spec.nodes) {
        nu.add(n);
    }

    std::string opamp_id;
    std::string fb_comp_id;
    std::string vsrc_id;

    for (const auto& conn : spec.connections) {
        if (conn.rhs.size() >= 3 && conn.rhs.substr(conn.rhs.size() - 3) == ".fb") {
            opamp_id = conn.rhs.substr(0, conn.rhs.find('.'));
            fb_comp_id = conn.lhs.substr(0, conn.lhs.find('.'));
            continue;
        }

        if (conn.lhs.size() >= 4 && conn.lhs.substr(conn.lhs.size() - 4) == ".out") {
            const std::string lcid = conn.lhs.substr(0, conn.lhs.find('.'));
            if (comps.count(lcid) && comps[lcid].spec->type == "OpAmp") {
                opamp_id = lcid;
                if (conn.rhs.find('.') != std::string::npos) {
                    vsrc_id = conn.rhs.substr(0, conn.rhs.find('.'));
                }
                continue;
            }
        }

        nu.unite(conn.lhs, conn.rhs);
    }

    OpAmp* opamp_ptr = nullptr;
        if (!opamp_id.empty()) {
            const auto* ospec = comps[opamp_id].spec;
            const double R_in = ospec->props.count("R_in") ? parse_si_value(ospec->props.at("R_in"), filepath, 0) : 1000.0;
            const double rail = ospec->props.count("rail") ? std::stod(ospec->props.at("rail")) : 1.0;

            if (!fb_comp_id.empty()) {
                auto& rebuilt = board.create_node<OpAmp>(*comps[fb_comp_id].ptr, R_in, rail);
                *dynamic_cast<OpAmp*>(comps[opamp_id].ptr) = std::move(rebuilt);
            }
            opamp_ptr = dynamic_cast<OpAmp*>(comps[opamp_id].ptr);
        }
    
    WDF circuit;
    const WDF output;
    Pedal pedal = create_pedal(spec.name, circuit, output);
}

Pedalboard load_bred_file(const std::string& filepath) {
    std::ifstream file(filepath);
    if (!file.is_open()) {
        throw std::runtime_error("Cannot open .bred file: " + filepath);
    }

    State state = Top;

    BoardSpec board_spec;
    PedalSpec current_pedal;
    CompSpec* current_comp = nullptr;

    std::string raw_line;
    int line_num = 0;
    while (std::getline(file, raw_line)) {
        line_num++;
        const std::string line = trim(strip_comment(raw_line));
        if (line.empty()) continue;

        if (starts_with(line, "@board ")) {
            if (state != State::Top) {
                throw std::runtime_error(filepath + ":" + std::to_string(line_num) + ": unexpected '@board' inside another block");
            }

            state = State::InBoard;
            board_spec.name = trim(line.substr(7));
            continue;
        }
        if (line == "/board") {
            if (state != State::InBoard) {
                throw std::runtime_error(filepath + ":" + std::to_string(line_num) + ": unexpected '/board'");
            }

            state = State::Top;
            continue;
        }

        if (starts_with(line, "@pedal ")) {
            if (state != State::InBoard) {
                throw std::runtime_error(filepath + ":" + std::to_string(line_num) + ": '@pedal' must be inside '@board'");
            }

            state = State::InPedal;
            current_pedal = PedalSpec{};
            current_pedal.name = trim(line.substr(7));
            continue;
        }
        if (line == "/pedal") {
            if (state != State::InPedal) {
                throw std::runtime_error(filepath + ":" + std::to_string(line_num) + ": unexpected '/pedal'");
            }

            board_spec.pedals.push_back(std::move(current_pedal));
            current_comp = nullptr;
            state = State::InBoard;
            continue;
        }

        if (line == "@components") {
            if (state != State::InPedal) {
                throw std::runtime_error(filepath + ":" + std::to_string(line_num) + ": '@components' must be inside '@pedal'");
            }

            state = State::InComponents;
            continue;
        }
        if (line == "/components") {
            if (state != State::InComponents) {
                throw std::runtime_error(filepath + ":" + std::to_string(line_num) + ": unexpected '/components'");
            }

            state = State::InPedal;
            continue;
        }

        if (line == "@nodes") {
            if (state != State::InPedal) {
                throw std::runtime_error(filepath + ":" + std::to_string(line_num) + ": '@nodes' must be inside '@pedal'");
            }

            state = State::InNodes;
            continue;
        }
        if (line == "/nodes") {
            if (state != State::InNodes) {
                throw std::runtime_error(filepath + ":" + std::to_string(line_num) + ": unexpected '/nodes'");
            }

            state = State::InPedal;
            continue;
        }

        if (line == "@connections") {
            if (state != State::InPedal) {
                throw std::runtime_error(filepath + ":" + std::to_string(line_num) + ": '@connections' must be inside '@pedal'");
            }

            state = State::InConnections;
            continue;
        }
        if (line == "/connections") {
            if (state != State::InConnections) {
                throw std::runtime_error(filepath + ":" + std::to_string(line_num) + ": unexpected '/connections'");
            }

            state = State::InPedal;
            continue;
        }

        if (line == "@routing") {
            if (state != State::InBoard) {
                throw std::runtime_error(filepath + ":" + std::to_string(line_num) + ": '@routing' must be inside '@board'");
            }

            state = State::InRouting;
            continue;
        }
        if (line == "/routing") {
            if (state != State::InRouting) {
                throw std::runtime_error(filepath + ":" + std::to_string(line_num) + ": unexpected '/routing'");
            }

            state = State::InBoard;
            continue;
        }

        switch(state) {
            case State::InBoard: {
                const auto colon = line.find(':');
                if (colon != std::string::npos && trim(line.substr(0, colon)) == "sample_rate") {
                    board_spec.sample_rate = parse_si_value(line.substr(colon + 1), filepath, line_num);
                }
                break;
            }

            case State::InPedal: {
                const auto colon = line.find(':');
                if (colon != std::string::npos && trim(line.substr(0, colon)) == "enabled") {
                    current_pedal.enabled = parse_bool(line.substr(colon + 1), filepath, line_num);
                }
                break;
            }

            case State::InComponents: {
                const auto colon = line.find(':');
                if (colon == std::string::npos) {
                    std::istringstream iss(line);
                    CompSpec comp;
                    if (!(iss >> comp.type >> comp.id)) {
                        throw std::runtime_error(filepath + ":" + std::to_string(line_num) + ": expected '<Type> <id>'");
                    }
                    current_pedal.components.push_back(std::move(comp));
                    current_comp = &current_pedal.components.back();
                } else {
                    if (current_comp == nullptr) {
                        throw std::runtime_error(filepath + ":" + std::to_string(line_num) + ": property without component");
                    }
                    const std::string key = trim(line.substr(0, colon));
                    const std::string val = trim(line.substr(colon + 1));
                    current_comp->props[key] = val;
                }
                break;
            }

            case State::InNodes: {
                current_pedal.nodes.insert(line);
                break;
            }

            case State::InConnections: {
                const auto arrow = line.find("->");
                if (arrow == std::string::npos) {
                    throw std::runtime_error(filepath + ":" + std::to_string(line_num) + ": expected '->'");
                }
                ConnSpec conn;
                conn.lhs = trim(line.substr(0, arrow));
                conn.rhs = trim(line.substr(arrow + 2));
                current_pedal.connections.push_back(std::move(conn));
                break;
            }

            case State::InRouting: {
                std::size_t pos = 0;
                while (pos < line.size()) {
                    const auto next = line.find("->", pos);
                    const std::string token = trim((next == std::string::npos) ? line.substr(pos) : line.substr(pos, next - pos));
                    if (!token.empty() && token != "INPUT" && token != "OUTPUT") {
                        board_spec.routing.push_back(token);
                    }
                    if (next == std::string::npos) {
                        break;
                    }
                    pos = next + 2;
                }
                break;
            }

            default: {
                throw std::runtime_error(filepath + ":" + std::to_string(line_num) + ": unexpected text outside '@board'");
            }
        }
    }

    if (state != State::Top) {
        throw std::runtime_error(filepath + ":" + std::to_string(line_num) + ": unclosed block at end of file");
    }

    Pedalboard board;
    board.set_sample_rate(board_spec.sample_rate);
    
    board.set_sample_rate(board_spec.sample_rate);
    board.update();
    return board;
}