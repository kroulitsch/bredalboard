#ifndef BREDALBOARD_PEDALBOARD_HH
#define BREDALBOARD_PEDALBOARD_HH

#include <components.hh>

#include <string>
#include <vector>
#include <memory>
#include <unordered_map>

struct Pedal {
    std::string name;
    WDF* circuit;
    const WDF* output_node;
    bool enabled = false;
};

inline Pedal create_pedal(std::string name, WDF& circuit, const WDF& output_node) {
    return Pedal{name, &circuit, &output_node};
}

class Pedalboard : public WDF {
    public:
        void add_pedal(const std::string& name, WDF& circuit, const WDF& output_node, bool enabled = false) {
            pedals.push_back({name, &circuit, &output_node, enabled});
            circuit.set_sample_rate(sample_rate);
        }

        void add_pedal(Pedal &pedal, bool enabled = false) {
            pedal.enabled = enabled;
            pedals.push_back(pedal);
            if (pedal.circuit != nullptr) {
                pedal.circuit->set_sample_rate(sample_rate);
            }
        }

        void toggle(const std::string& name) {
            for (auto& pedal : pedals) {
                if (pedal.name == name) {
                    pedal.enabled = !pedal.enabled;
                    pedal.circuit->update();
                    return;
                }
            }
        }

        void set_sample_rate(double sr) override {
            sample_rate = sr;
            for (auto& pedal : pedals) {
                if (pedal.circuit != nullptr) {
                    pedal.circuit->set_sample_rate(sr);
                }
            }
        }

        void update() override {
            for (auto& pedal : pedals) {
                if (pedal.circuit != nullptr) {
                    pedal.circuit->update();
                }
            }
        }

        void process_sample(double v_in) override {
            double signal = v_in;

            for (auto& pedal : pedals) {
                if (pedal.enabled && pedal.circuit != nullptr && pedal.output_node != nullptr) {
                    pedal.circuit->process_sample(signal);
                    signal = pedal.output_node->get_voltage();
                }
            }

            a = signal;
            b = signal;
        }

        Pedal *get_pedal(const std::string& name) {
            for (auto& pedal : pedals) {
                if (pedal.name == name) {
                    return &pedal;
                }
            }

            return nullptr;
        }

        template <typename T, typename... Args>
        T& create_node(Args&&... args) {
            auto ptr = std::make_unique<T>(std::forward<Args>(args)...);
            T& ref = *ptr;
            owned_nodes.push_back(std::move(ptr));
            return ref;
        }

        void register_pot(const std::string& id, Potentiometer* pot) {
            potentiometers[id] = pot;
        }

        Potentiometer* get_pot(const std::string& id) {
            auto it = potentiometers.find(id);
            return (it != potentiometers.end()) ? it->second : nullptr;
        }

        void set_pot(const std::string& id, double val) {
            auto it = potentiometers.find(id);
            if (it != potentiometers.end()) {
                it->second->set_position(val);
                update();
            }
        }

        const std::vector<Pedal>& get_pedals() const {
            return pedals;
        }

        std::vector<std::pair<std::string, double>> get_pot_list() const {
            std::vector<std::pair<std::string, double>> res;
            for (const auto& [id, pot] : potentiometers) {
                res.emplace_back(id, pot ? pot->get_position() : 0.5);
            }
            return res;
        }

    protected:
        std::vector<Pedal> pedals;
        std::vector<std::unique_ptr<WDF>> owned_nodes;
        std::unordered_map<std::string, Potentiometer*> potentiometers;
};

#endif