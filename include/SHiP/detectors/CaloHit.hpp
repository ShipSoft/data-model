#pragma once
#include <cstdint>

#include "SHiP/RecHit.hpp"

namespace SHiP {

/// Digitised calorimeter hit: the response of one SiPM channel.
///
/// The digitisation writes one CaloHit per SiPM channel with a signal, after
/// summing the light of every simulated hit that reaches that channel. For
/// such a hit, the members of `rec_hit` mean:
/// - `detector_id`: `detector_id::Calorimeter`;
/// - `position`: the centre of the SiPM channel [mm];
/// - `energy_deposit`: the summed deposit of the hits read out by the
///   channel [GeV];
/// - `time`: the time of the channel's signal, on the same global clock as
///   `SimHit::time` [ns];
/// - `track_id`, `pdg_code`: the simulated particle with the largest
///   deposit in the channel, or 0 if none (a channel with dark counts only);
/// - `momentum`, `path_length`: no meaning for a channel, left at 0.
///
/// CaloHits written by data-model v0.6.0 carry `rec_hit` only and read back
/// with `channel`, `n_photoelectrons` and `adc` at their defaults.
struct CaloHit {
  RecHit rec_hit;  ///< The hit in common form, see above
  /// SiPM channel, numbered by the digitisation's channel map; -1 if not set
  std::int32_t channel{-1};
  /// Photoelectrons in the channel [p.e.]: the Poisson draw plus dark counts
  /// and crosstalk. Whole numbers once drawn; a double so that a model can
  /// also store an undrawn expectation or a gain-smeared charge in p.e.
  double n_photoelectrons{0};
  std::int32_t adc{0};  ///< Digitised signal [ADC counts]

  bool operator==(CaloHit const&) const = default;
};

}  // namespace SHiP
