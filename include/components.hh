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

            const double b_tree = tree->get_reflected();
            set_incident(b_tree + v_in);
            tree->set_incident(b - v_in);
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

        void process_sample(double v_in) override {
            double out = v_in * gain;

            if (out > rail) {
                out = rail;
            } else if (out < -rail) {
                out = -rail;
            }

            a = out;
            b = out;
        }

    protected:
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

#endif