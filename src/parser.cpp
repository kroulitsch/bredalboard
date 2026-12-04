#include <parser.hh>

#include <string>
#include <cctype>
#include <fstream>
#include <stdexcept>
#include <sstream>
#include <unordered_set>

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

struct Edge {
    WDF* elem = nullptr;
    std::string n1, n2;
    bool is_diode = false;
    bool is_source = false;
};

WDF* reduce_tree(Pedalboard& board, std::vector<Edge> edges) {
    WDF* diode = nullptr;
    std::erase_if(edges, [&](const Edge& e) {
        if (e.is_diode) { diode = e.elem; return true; }
        return false;
    });

    while (edges.size() > 1) {
        bool changed = false;

        for (size_t i = 0; i < edges.size() && !changed; ++i) {
            for (size_t j = i + 1; j < edges.size(); ++j) {
                if ((edges[i].n1 == edges[j].n1 && edges[i].n2 == edges[j].n2) ||
                    (edges[i].n1 == edges[j].n2 && edges[i].n2 == edges[j].n1)) {
                    edges[i].elem = &board.create_node<ParallelAdaptor>(*edges[i].elem, *edges[j].elem);
                    edges.erase(edges.begin() + j);
                    changed = true;
                }
            }
        }
        if (changed) continue;

        std::unordered_map<std::string, int> deg;
        for (const auto& e : edges) { deg[e.n1]++; deg[e.n2]++; }

        for (const auto& [u, d] : deg) {
            if (u == "GND" || d != 2) continue;
            size_t a = SIZE_MAX, b = SIZE_MAX;
            for (size_t i = 0; i < edges.size(); ++i) {
                if (edges[i].n1 == u || edges[i].n2 == u) (a == SIZE_MAX ? a : b) = i;
            }
            edges[a].elem = &board.create_node<SeriesAdaptor>(*edges[a].elem, *edges[b].elem);
            edges[a].n1 = (edges[a].n1 == u) ? edges[a].n2 : edges[a].n1;
            edges[a].n2 = (edges[b].n1 == u) ? edges[b].n2 : edges[b].n1;
            edges.erase(edges.begin() + b);
            changed = true;
            break;
        }
        if (!changed) throw std::runtime_error("Circuit is not series-parallel reducible");
    }

    if (diode) {
        auto* d = dynamic_cast<Diode*>(diode);
        *d = std::move(board.create_node<Diode>(*edges[0].elem, d->get_threshold()));
        return d;
    }
    return edges[0].elem;
}
 
void compile_pedal(Pedalboard& board, const PedalSpec& spec, const std::string& filepath) {
    std::unordered_map<std::string, InstantiatedComp> comps;
    std::vector<std::string> opamp_order;

    for (const auto& comp : spec.components) {
        WDF* created = nullptr;
        if (comp.type == "Resistor")      created = &board.create_node<Resistor>(parse_si_value(comp.props.at("R"), filepath, 0));
        else if (comp.type == "Capacitor") created = &board.create_node<Capacitor>(parse_si_value(comp.props.at("C"), filepath, 0));
        else if (comp.type == "Inductor")  created = &board.create_node<Inductor>(parse_si_value(comp.props.at("L"), filepath, 0));
        else if (comp.type == "VoltageSource") created = &board.create_node<VoltageSource>(parse_si_value(comp.props.at("R"), filepath, 0));
        else if (comp.type == "Diode")     created = &board.create_node<Diode>(comp.props.count("threshold") ? std::stod(comp.props.at("threshold")) : 0.7);
        else if (comp.type == "Potentiometer") {
            auto& pot = board.create_node<Potentiometer>(
                parse_si_value(comp.props.at("R_max"), filepath, 0),
                comp.props.count("pos") ? std::stod(comp.props.at("pos")) : 0.5,
                comp.props.count("is_log") ? parse_bool(comp.props.at("is_log"), filepath, 0) : false
            );
            created = &pot;
            board.register_pot(spec.name + "." + comp.id, &pot);
        } else if (comp.type == "OpAmp") {
            const double R_in = comp.props.count("R_in") ? parse_si_value(comp.props.at("R_in"), filepath, 0) : 1000.0;
            const double rail = comp.props.count("rail") ? std::stod(comp.props.at("rail")) : 1.0;
            created = &board.create_node<OpAmp>(1.0, rail, R_in);
            opamp_order.push_back(comp.id);
        } else {
            throw std::runtime_error(filepath + ": unknown component '" + comp.type + "'");
        }
        comps[comp.id] = {&comp, created};
    }

    NodeUnion nu;
    nu.add("GND"); nu.add("IN"); nu.add("OUT");
    std::unordered_map<std::string, std::string> oa_fb, oa_vsrc;
    std::unordered_set<std::string> skip_ids;

    for (const auto& c : spec.connections) {
        if (c.rhs.ends_with(".fb")) {
            const std::string oa = c.rhs.substr(0, c.rhs.find('.'));
            const std::string fb = c.lhs.substr(0, c.lhs.find('.'));
            oa_fb[oa] = fb;
            skip_ids.insert(fb);
        } else if (c.lhs.ends_with(".out") && comps.count(c.lhs.substr(0, c.lhs.find('.'))) &&
                   comps[c.lhs.substr(0, c.lhs.find('.'))].spec->type == "OpAmp") {
            const std::string oa = c.lhs.substr(0, c.lhs.find('.'));
            oa_vsrc[oa] = c.rhs.substr(0, c.rhs.find('.'));
        } else {
            nu.unite(c.lhs, c.rhs);
        }
    }

    for (const auto& oa_id : opamp_order) {
        skip_ids.insert(oa_id);
        if (oa_fb.count(oa_id)) {
            const auto* s = comps[oa_id].spec;
            const double R_in = s->props.count("R_in") ? parse_si_value(s->props.at("R_in"), filepath, 0) : 1000.0;
            const double rail = s->props.count("rail") ? std::stod(s->props.at("rail")) : 1.0;
            *dynamic_cast<OpAmp*>(comps[oa_id].ptr) = std::move(board.create_node<OpAmp>(*comps[oa_fb[oa_id]].ptr, R_in, rail));
        }
    }

    std::vector<Edge> edges;
    std::string clip_node;
    for (const auto& comp : spec.components) {
        if (skip_ids.count(comp.id)) continue;
        const bool is_src = (comp.type == "VoltageSource");
        const bool is_dio = (comp.type == "Diode");
        const std::string n1 = is_src ? nu.root_name(comp.id + ".out") : nu.root_name(comp.id + ".in");
        const std::string n2 = is_src ? "GND" : nu.root_name(comp.id + ".out");
        if (is_dio) clip_node = (n1 == "GND") ? n2 : n1;
        edges.push_back({comps[comp.id].ptr, n1, n2, is_dio, is_src});
    }

    std::vector<Edge> pre_edges, post_edges;
    if (!clip_node.empty()) {
        for (const auto& e : edges) {
            const bool at_clip = (e.n1 == clip_node || e.n2 == clip_node);
            const bool to_gnd  = (e.n1 == "GND" || e.n2 == "GND");
            if (e.is_diode || e.is_source || (at_clip && to_gnd)) pre_edges.push_back(e);
            else post_edges.push_back(e);
        }
    } else {
        pre_edges = edges;
    }

    WDF* chain = nullptr;
    auto add_stage = [&](WDF* tap, WDF* next) {
        chain = (chain == nullptr) ? next : &board.create_node<Stage>(*chain, *tap, *next);
    };

    for (const auto& oa_id : opamp_order) {
        WDF* oa = comps[oa_id].ptr;
        add_stage(chain ? chain : oa, oa);
        if (oa_vsrc.count(oa_id)) add_stage(oa, comps[oa_vsrc[oa_id]].ptr);
    }

    WDF* tree1 = reduce_tree(board, pre_edges);
    add_stage(chain, tree1);

    if (!post_edges.empty()) {
        WDF* tap = tree1;
        for (const auto& e : pre_edges) {
            if (!e.is_diode && !e.is_source) { tap = e.elem; break; }
        }
        add_stage(tap, reduce_tree(board, post_edges));
    }

    const std::string out_root = nu.root_name("OUT");
    WDF* output_elem = chain;
    for (const auto& e : edges) {
        if (e.n1 == out_root || e.n2 == out_root) output_elem = e.elem;
    }

    Pedal pedal = create_pedal(spec.name, *chain, *output_elem);
    board.add_pedal(pedal, spec.enabled);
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
    std::unordered_map<std::string, const PedalSpec*> pedal_map;
    for (const auto& p : board_spec.pedals) {
        pedal_map[p.name] = &p;
    }

    if (!board_spec.routing.empty()) {
        for (const auto& pname : board_spec.routing) {
            auto it = pedal_map.find(pname);
            if (it == pedal_map.end()) {
                throw std::runtime_error(filepath + ": routing references unknown pedal '" + pname + "'");
            }

            compile_pedal(board, *it->second, filepath);
        }
    } else {
        for (const auto& p : board_spec.pedals) {
            compile_pedal(board, p, filepath);
        }
    }

    board.update();
    return board;
}