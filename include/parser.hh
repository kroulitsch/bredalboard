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

class NodeUnion {
    public:
        int add(const std::string& name) {
            auto it = id_map.find(name);
            if(it != id_map.end()) {
                return it->second;
            }

            const int id = static_cast<int>(parent.size());
            parent.push_back(id);
            names.push_back(name);
            id_map[name] = id;

            return id;
        }

        int find(int x) {
            if (parent[x] == x) {
                return x;
            }

            return parent[x] = find(parent[x]);
        }

        void unite(const std::string& a, const std::string& b) {
            const int ra = find(add(a));
            const int rb = find(add(b));

            if (ra != rb) {
                if (names[rb] == "GND") {
                    parent[ra] = rb;
                } else {
                    parent[rb] = ra;
                }
            }
        }

        std::string root_name(const std::string& name) {
            auto it = id_map.find(name);
            if (it == id_map.end()) {
                return name;
            }
            return names[find(it->second)];
        }

    private:
        std::vector<int> parent;
        std::vector<std::string> names;
        std::unordered_map<std::string, int> id_map;
};

std::string trim(const std::string& s);
std::string strip_comment(const std::string& s);
bool starts_with(const std::string& s, const std::string& prefix);
double parse_si_value(const std::string& raw, const std::string& filepath, int line_num);
bool parse_bool(const std::string& raw, const std::string& filepath, int line_num);

void compile_pedal(Pedalboard& board, const PedalSpec& spec, const std::string& filepath);

Pedalboard load_bred_file(const std::string& filepath);

#endif