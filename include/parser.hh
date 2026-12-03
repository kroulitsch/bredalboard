#ifndef BREDALBOARD_PARSER_HH
#define BREDALBOARD_PARSER_HH

#include <pedalboard.hh>

#include <string>
#include <unordered_map>
#include <set>
#include <vector>

enum State {Top, InBoard, InPedal, InComponents, InNodes, InConnections, InRouting};

struct CompSpec {
    std::string type;
    std::string id;
    std::unordered_map<std::string, std::string> props;
};

struct ConnSpec {
    std::string lhs;
    std::string rhs;
};

struct PedalSpec {
    std::string name;
    bool enabled = true;
    std::vector<CompSpec> components;
    std::set<std::string> nodes;
    std::vector<ConnSpec> connections;
};

struct BoardSpec {
    std::string name = "Untitled";
    double sample_rate = 44100.0;
    std::vector<PedalSpec> pedals;
    std::vector<std::string> routing;
};

struct InstantiatedComp {
    const CompSpec* spec = nullptr;
    WDF* ptr = nullptr;
};

std::string trim(const std::string& s);
std::string strip_comment(const std::string& s);
bool starts_with(const std::string& s, const std::string& prefix);
double parse_si_value(const std::string& raw, const std::string& filepath, int line_num);
bool parse_bool(const std::string& raw, const std::string& filepath, int line_num);

void compile_pedal(Pedalboard& board, const PedalSpec& spec, const std::string& filepath);

Pedalboard load_bred_file(const std::string& filepath);

#endif