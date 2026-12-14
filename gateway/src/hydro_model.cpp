#include "hydro_model.hpp"

#include <cmath>
#include <stdexcept>
#include <string>

extern "C" {
#include "hydro.h"
}

namespace pump {
namespace {

void requireFinite(double v, const char* name)
{
    if (!std::isfinite(v))
        throw std::invalid_argument(std::string(name) + " must be finite");
}

}  // namespace

double HydroModel::pumpHead(double q, double h0, double a, double b) const
{
    requireFinite(q, "q");
    requireFinite(h0, "h0");
    requireFinite(a, "a");
    requireFinite(b, "b");
    return hydro_pump_head(q, h0, a, b);
}

double HydroModel::pumpEfficiency(double q, double q_bep, double eta_max) const
{
    requireFinite(q, "q");
    requireFinite(q_bep, "q_bep");
    requireFinite(eta_max, "eta_max");
    return hydro_pump_efficiency(q, q_bep, eta_max);
}

double HydroModel::systemHead(double q, double h_static, double k) const
{
    requireFinite(q, "q");
    requireFinite(h_static, "h_static");
    requireFinite(k, "k");
    return hydro_system_head(q, h_static, k);
}

double HydroModel::operatingPoint(double h0, double a, double b,
                                  double h_static, double k, double q_max,
                                  double tol) const
{
    requireFinite(h0, "h0");
    requireFinite(a, "a");
    requireFinite(b, "b");
    requireFinite(h_static, "h_static");
    requireFinite(k, "k");
    requireFinite(q_max, "q_max");
    requireFinite(tol, "tol");
    if (!(q_max > 0.0))
        throw std::invalid_argument("q_max must be > 0");
    if (!(tol > 0.0))
        throw std::invalid_argument("tol must be > 0");

    double q = 0.0;
    const int status = hydro_operating_point(h0, a, b, h_static, k, q_max, tol, &q);
    if (status == 1)
        throw std::invalid_argument("hydro_operating_point rejected its arguments");
    if (status == 2)
        throw std::runtime_error(
            "no operating point: pump and system curves do not cross in [0, q_max]");
    if (status != 0)
        throw std::runtime_error("hydro_operating_point failed with status " +
                                 std::to_string(status));
    return q;
}

void HydroModel::forecastLevels(std::span<const double> inflow,
                                std::span<const double> outflow, double level0,
                                double area, double height, double dt,
                                std::span<double> out) const
{
    if (inflow.size() != outflow.size())
        throw std::invalid_argument("inflow and outflow must have the same size");
    if (out.size() != inflow.size())
        throw std::invalid_argument("out must have the same size as inflow");
    requireFinite(level0, "level0");
    requireFinite(area, "area");
    requireFinite(height, "height");
    requireFinite(dt, "dt");
    if (!(area > 0.0))
        throw std::invalid_argument("area must be > 0");
    if (height < 0.0)
        throw std::invalid_argument("height must be >= 0");
    if (dt < 0.0)
        throw std::invalid_argument("dt must be >= 0");
    for (double v : inflow)
        requireFinite(v, "inflow element");
    for (double v : outflow)
        requireFinite(v, "outflow element");

    if (inflow.empty())
        return;

    const int status = hydro_forecast_levels(inflow.data(), outflow.data(),
                                             inflow.size(), level0, area,
                                             height, dt, out.data());
    if (status != 0)
        throw std::invalid_argument("hydro_forecast_levels rejected its arguments");
}

std::vector<double> HydroModel::forecastLevels(std::span<const double> inflow,
                                               std::span<const double> outflow,
                                               double level0, double area,
                                               double height, double dt) const
{
    std::vector<double> out(inflow.size());
    forecastLevels(inflow, outflow, level0, area, height, dt, std::span<double>(out));
    return out;
}

}  // namespace pump
