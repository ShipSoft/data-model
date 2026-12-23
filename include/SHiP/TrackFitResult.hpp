#pragma once

#include <array>
#include <cstdint>
#include <vector>

namespace SHiP {

/// Track fit result
struct TrackFitResult {
  std::int32_t n_meas{0};
  std::int32_t fit_status{1};  ///< 0 = success, 1 = failure
  double chi2{0};
  std::int32_t ndf{0};
  /// Quantities evaluated at the reference surface
  double q_over_p{0};
  double phi{0};
  double theta{0};
  double time{0};  ///< smoothed time at the reference surface [ns]
  std::array<double, 3> ref_loc{
      0, 0, 0};  ///< global position on the reference surface [mm]
  /// Quantities evaluated at each state
  /// Note these are only for states retained by the fitted track.
  /// Positions are global x and y, comparable with hit positions.
  std::vector<double> input_measurements_x;   ///< measured global x [mm]
  std::vector<double> input_measurements_y;   ///< measured global y [mm]
  std::vector<double> input_measurements_t;   ///< measured time [ns]
  std::vector<double> fitted_measurements_x;  ///< smoothed global x [mm]
  std::vector<double> fitted_measurements_y;  ///< smoothed global y [mm]
  std::vector<double> fitted_measurements_t;  ///< smoothed time [ns]
  /// Residuals defined as the measured - smoothed states, in each
  /// measurement surface's local frame (loc0, loc1)
  /// Note these are biased as the smoothed includes the hit
  std::vector<double> residuals_x;  ///< measured - smoothed loc0 [mm]
  std::vector<double> residuals_y;  ///< measured - smoothed loc1 [mm]
  std::vector<double> residuals_t;  ///< measured - smoothed time [ns]

  bool operator==(TrackFitResult const&) const = default;
};
}  // namespace SHiP
