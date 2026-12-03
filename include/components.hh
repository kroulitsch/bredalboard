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
};

class Capacitor : public WDF {
    public:
        Capacitor(double capacitance) : C(capacitance) {
            update();
        }

        void update() override {
            R = 1.0 / (2.0 * C * sample_rate);
        }

        void set_incident(double a_) override {
            a = a_;
            b = a;
        }

    protected:
        double C = 1e-6;
};

class Inductor : public WDF {
    public:
        Inductor(double inductance) : L(inductance) {
            update();
        }

        void update() override {
            R = 2.0 * L * sample_rate;
        }

        void set_incident(double a_) override {
            a = a_;
            b = a;
        }

        double get_reflected() override {
            return -b;
        }

    protected:
        double L = 1e-3;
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

            const double a_left = left.get_reflected();
            const double a_right = right.get_reflected();
            const double sum = a + a_left + a_right;

            left.set_incident(a_left - w_left * sum);
            right.set_incident(a_right - w_right * sum);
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
            b = b_left + b_right + a;
            return b;
        }

        void set_incident(double a_) override {
            a = a_;

            const double b_left = left.get_reflected();
            const double b_right = right.get_reflected();
            const double b_sum = b_left + b_right;

            left.set_incident(b + w_left * b_sum);
            right.set_incident(b + w_right * b_sum);
        }

    protected:
        WDF& left;
        WDF& right;
        double w_left = 0.5;
        double w_right = 0.5;
};

#endif