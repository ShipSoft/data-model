#pragma once
#include "SHiP/RecHit.hpp"

namespace SHiP {

/// Hit reconstructed by a layer of the straw tubes spectrometer
struct StrawTubesHit {
  RecHit rec_hit;  ///< The reconstructed hit

  bool operator==(StrawTubesHit const&) const = default;
};

}  // namespace SHiP
