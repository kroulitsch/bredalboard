#ifndef BREDALBOARD_WDF_HH
#define BREDALBOARD_WDF_HH

class WDF {
    public:
        virtual ~WDF() = default;

        virtual void set_sample_rate(double sr) {
            sample_rate = sr;
            update();
        }

        virtual void update() {}

        virtual double get_reflected() {
            return b;
        }

        virtual void set_incident(double a_) {
            a = a_;
        }

        virtual void process_sample(double v_in) {
            const double b_root = get_reflected();
            const double a_root = 2.0 * v_in - b_root;
            set_incident(a_root);
        }

        double get_resistance() const {
            return R;
        }

        double get_voltage() const {
            return (a + b) * 0.5;
        }

    protected:
        double R = 1.0;
        double a = 0.0;
        double b = 0.0;
        double sample_rate = 48000.0;
};

#endif