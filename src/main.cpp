#include <components.hh>

#include <iostream>
#include <vector>

int main() {
    const double sample_rate = 48000.0;

    Resistor series_resistor(1000.0);
    Inductor inductor(10e-3);
    Capacitor capacitor(100e-9);

    ParallelAdaptor parallel(inductor, capacitor);
    SeriesAdaptor series(series_resistor, parallel);

    series.set_sample_rate(sample_rate);

    const int num_samples = 16;
    std::vector<double> input(num_samples, 0.0);
    input[0] = 1.0;

    for (int i = 0; i < num_samples; ++i) {
        series.set_incident(input[i]);
        const double out = series.get_reflected();

        std::cout << "sample " << i
                  << " | in: " << input[i]
                  << " | out: " << out << '\n';
    }

    return 0;
}