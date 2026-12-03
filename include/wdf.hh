#ifndef BREDALBOARD_WDF_HH
#define BREDALBOARD_WDF_HH

class WDF {
    public:
        virtual ~WDF() = default;

        virtual void set_sample_rate(double sample_rate_) {
            sample_rate = sample_rate_;
            update();
        }

        virtual void update() {}

        virtual void set_incident(double a_) {
            a = a_;
        }

        virtual double get_reflected() {
            return b;
        }

        double get_resistance() const {
            return R;
        }

    protected:
        double sample_rate = 48000.0;
        double R = 1.0;
        double a = 0.0;
        double b = 0.0;
};

#endif