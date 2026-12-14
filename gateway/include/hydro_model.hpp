#ifndef PUMP_HYDRO_MODEL_HPP
#define PUMP_HYDRO_MODEL_HPP

#include <span>
#include <vector>

namespace pump {

// C++ wrapper over the Fortran hydraulic model (hydro/include/hydro.h).
// Arguments are validated before any call crosses the C/Fortran boundary.
// Invalid arguments throw std::invalid_argument; a solver result that
// reports no solution throws std::runtime_error.
class HydroModel {
public:
    // Pump head: H = h0 - a*q - b*q^2.
    double pumpHead(double q, double h0, double a, double b) const;

    // Efficiency, clamped to >= 0; 0 when q_bep <= 0.
    double pumpEfficiency(double q, double q_bep, double eta_max) const;

    // Static system curve: H = h_static + k*q^2.
    double systemHead(double q, double h_static, double k) const;

    // Flow where pump head equals system head, searched in [0, q_max].
    // Throws std::invalid_argument if q_max <= 0 or tol <= 0 or any value is
    // not finite; std::runtime_error if the curves do not cross in [0, q_max].
    double operatingPoint(double h0, double a, double b, double h_static,
                          double k, double q_max, double tol) const;

    // Reservoir level forecast (explicit Euler, clamped to [0, height]).
    // inflow, outflow and out must have the same size, else
    // std::invalid_argument. Empty spans return without calling Fortran.
    void forecastLevels(std::span<const double> inflow,
                        std::span<const double> outflow, double level0,
                        double area, double height, double dt,
                        std::span<double> out) const;

    std::vector<double> forecastLevels(std::span<const double> inflow,
                                       std::span<const double> outflow,
                                       double level0, double area,
                                       double height, double dt) const;
};

}  // namespace pump

#endif
