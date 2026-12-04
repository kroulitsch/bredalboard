#ifndef BREDALBOARD_COMPONENTS_HH
#define BREDALBOARD_COMPONENTS_HH

#include <wdf.hh>

class Resistor : public WDF {
    public:
        Resistor(double resistance) {
            R = resistance;
        }

        double get_reflected() override {
            return 0.0;
        }

        void set_incident(double a_) override {
            a = a_;
            b = 0.0;
        }
};

class Capacitor : public WDF {
    public:
        Capacitor(double capacitance) : C(capacitance) {
            update();
        }

        void update() override {
            R = 1.0 / (2.0 * C * sample_rate);
        }

        double get_reflected() override {
            return state;
        }

        void set_incident(double a_) override {
            b = state;
            a = a_;
            state = a_;
        }

    protected:
        double C = 1e-6;
        double state = 0.0;
};

class Inductor : public WDF {
    public:
        Inductor(double inductance) : L(inductance) {
            update();
        }

        void update() override {
            R = 2.0 * L * sample_rate;
        }

        double get_reflected() override {
            return -state;
        }

        void set_incident(double a_) override {
            b = -state;
            a = a_;
            state = a_;
        }

    protected:
        double L = 1e-3;
        double state = 0.0;
};

class SeriesAdaptor : public WDF {
    public:
        SeriesAdaptor(WDF& left_, WDF& right_) : left(left_), right(right_) {
            update();
        }

        void set_sample_rate(double sr) override {
            sample_rate = sr;
            left.set_sample_rate(sr);
            right.set_sample_rate(sr);
            update();
        }

        void update() override {
            left.update();
            right.update();

            const double R_left = left.get_resistance();
            const double R_right = right.get_resistance();
            R = R_left + R_right;

            w_left = (R != 0.0) ? (R_left / R) : 0.0;
            w_right = (R != 0.0) ? (R_right / R) : 0.0;
        }

        double get_reflected() override {
            const double b_left = left.get_reflected();
            const double b_right = right.get_reflected();
            b = -(b_left + b_right);
            return b;
        }

        void set_incident(double a_) override {
            a = a_;

            const double b_left = left.get_reflected();
            const double b_right = right.get_reflected();
            const double diff = a + b_left + b_right;

            left.set_incident(b_left - w_left * diff);
            right.set_incident(b_right - w_right * diff);
        }

    protected:
        WDF& left;
        WDF& right;
        double w_left = 0.5;
        double w_right = 0.5;
};

class ParallelAdaptor : public WDF {
    public:
        ParallelAdaptor(WDF& left_, WDF& right_) : left(left_), right(right_) {
            update();
        }

        void set_sample_rate(double sr) override {
            sample_rate = sr;
            left.set_sample_rate(sr);
            right.set_sample_rate(sr);
            update();
        }

        void update() override {
            left.update();
            right.update();

            const double R_left = left.get_resistance();
            const double R_right = right.get_resistance();

            const double G_left = (R_left != 0.0) ? (1.0 / R_left) : 0.0;
            const double G_right = (R_right != 0.0) ? (1.0 / R_right) : 0.0;
            const double G = G_left + G_right;

            R = (G != 0.0) ? (1.0 / G) : 0.0;
            w_left = (G != 0.0) ? (G_left / G) : 0.0;
            w_right = (G != 0.0) ? (G_right / G) : 0.0;
        }

        double get_reflected() override {
            const double b_left = left.get_reflected();
            const double b_right = right.get_reflected();
            b = w_left * b_left + w_right * b_right;
            return b;
        }

        void set_incident(double a_) override {
            a = a_;

            const double b_left = left.get_reflected();
            const double b_right = right.get_reflected();
            const double b_out = w_left * b_left + w_right * b_right;
            b = b_out;

            left.set_incident(a + b_out - b_left);
            right.set_incident(a + b_out - b_right);
        }

    protected:
        WDF& left;
        WDF& right;
        double w_left = 0.5;
        double w_right = 0.5;
};

class Diode : public WDF {
    public:
        Diode(WDF& tree_, double threshold_ = 0.7) : tree(&tree_), threshold(threshold_) {
            update();
        }

        Diode(double threshold_ = 0.7)
            : threshold(threshold_) {}

        void set_sample_rate(double sr) override {
            sample_rate = sr;
            if (tree != nullptr) {
                tree->set_sample_rate(sr);
            }
            update();
        }

        void update() override {
            if (tree != nullptr) {
                tree->update();
                R = tree->get_resistance();
            }
        }

        void set_resistance(double R_) {
            R = R_;
        }

        void set_incident(double a_) override {
            a = a_;

            if (a > threshold) {
                b = 2.0 * threshold - a;
            } else if (a < -threshold) {
                b = -2.0 * threshold - a;
            } else {
                b = a;
            }
        }

        void process_sample(double v_in) override {
            if (tree == nullptr) {
                WDF::process_sample(v_in);
                return;
            }

            set_incident(tree->get_reflected());
            tree->set_incident(b);
        }

        double get_threshold() {
            return threshold;
        }

    protected:
        WDF* tree = nullptr;
        double threshold = 0.7;
};

class OpAmp : public WDF {
    public:
        OpAmp(double gain_ = 10.0, double rail_ = 1.0, double R_ = 1000.0) : gain(gain_), rail(rail_) {
            R = R_;
        }

        OpAmp(WDF& feedback_, double R_in_, double rail_ = 1.0, double R_ = 1000.0) : feedback(&feedback_), R_in(R_in_), rail(rail_) {
            R = R_;
        }

        void process_sample(double v_in) override {
            const double current_gain = (feedback != nullptr && R_in > 0.0)
                ? (1.0 + feedback->get_resistance() / R_in)
                : gain;

            double out = v_in * current_gain;

            if (out > rail) {
                out = rail;
            } else if (out < -rail) {
                out = -rail;
            }

            a = out;
            b = out;
        }

    protected:
        WDF* feedback = nullptr;
        double R_in = 1000.0;
        double gain = 10.0;
        double rail = 1.0;
};

class Stage : public WDF {
    public:
        Stage(WDF& first_, const WDF& first_out_, WDF& second_) : first(first_), first_out(first_out_), second(second_) {}

        void set_sample_rate(double sr) override {
            sample_rate = sr;
            first.set_sample_rate(sr);
            second.set_sample_rate(sr);
        }

        void update() override {
            first.update();
            second.update();
        }

        void process_sample(double v_in) override {
            first.process_sample(v_in);
            second.process_sample(first_out.get_voltage());
        }

    protected:
        WDF& first;
        const WDF& first_out;
        WDF& second;
};

class Potentiometer : public Resistor {
    public:
        Potentiometer(double R_max_, double position_ = 0.5, bool is_log_ = false) : Resistor(R_max_ * position_), R_max(R_max_), is_log(is_log_), position(position_) {
            set_position(position);
        }

        void set_position(double pos) {
            position = pos;
            if (pos < 0.0) pos = 0.0;
            if (pos > 1.0) pos = 1.0;

            const double mapped = is_log ? (pos * pos) : pos;
            R = 1e-3 + mapped * (R_max - 1e-3);
        }

        double get_position() {
            return position;
        }

    protected:
        double R_max = 10000.0;
        bool is_log = false;
        double position;
};

class VoltageSource : public WDF {
    public:
        VoltageSource(double R_ = 1000.0) {
            R = R_;
        }

        void set_voltage(double v) {
            v_src = v;
            b = v_src;
        }

        void set_incident(double a_) override {
            a = a_;
            b = v_src;
        }

        double get_reflected() override {
            b = v_src;
            return b;
        }

        void process_sample(double v_in) override {
            set_voltage(v_in);
        }

    protected:
        double v_src = 0.0;
};

#endif