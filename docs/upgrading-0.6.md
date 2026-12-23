# Upgrading to 0.6.0

data-model 0.6.0 renamed the public members, accessors and free functions
from lowerCamelCase to snake_case, and moved the unit vocabulary from `ship`
to `SHiP`. C++ code stops compiling and points at the old names. Python code
fails at run time, so this page lists every rename.

## Reading files from before 0.6.0

Files written by 0.5.0 and earlier keep the old member names on disk. What a
reader sees depends on how it reads them:

- **C++ and PyROOT with the data-model library** load the objects into the
  current classes. Read rules in `include/SHiP/LinkDef.h` map each old name to
  the new one, so `p.pdg_code` works for old and new files alike. The rules
  need ROOT 6.42 or later and RNTuple; TTree is not supported. One exception:
  0.6.0 itself cannot read the old `recHit` member of the detector hit
  classes (`UBTHit`, `SBTHit`, `TimeDetHit`, `StrawTubesHit`, `CaloHit`) and
  stops with a `Fatal` error. Use 0.7.0 or later for those files.
- **Tools that read the columns without the library** (uproot, or
  RDataFrame column names) see the names that are on disk: camelCase in files
  from 0.5.0 and earlier, snake_case from 0.6.0 on. Code that reads both needs
  both spellings, for example `particles.pdgCode` and `particles.pdg_code`.

## Data members

| Class | Old name | New name |
|-------|----------|----------|
| `MCParticle` | `pdgCode` | `pdg_code` |
| | `motherId` | `mother_id` |
| `SimHit` | `detectorId` | `detector_id` |
| | `geometryNodeId` | `geometry_node_id` |
| | `trackId` | `track_id` |
| | `pdgCode` | `pdg_code` |
| | `energyDeposit` | `energy_deposit` |
| | `pathLength` | `path_length` |
| `SimParticle` | `trackId` | `track_id` |
| | `parentId` | `parent_id` |
| | `pdgCode` | `pdg_code` |
| | `creatorProcess` | `creator_process` |
| `RecHit` | `detectorId` | `detector_id` |
| | `trackId` | `track_id` |
| | `pdgCode` | `pdg_code` |
| | `energyDeposit` | `energy_deposit` |
| | `pathLength` | `path_length` |
| `RecParticle` | `trackId` | `track_id` |
| | `parentId` | `parent_id` |
| | `pdgCode` | `pdg_code` |
| | `creatorProcess` | `creator_process` |
| | `ipPV` | `ip_pv` |
| `TrackFitResult` | `nMeas` | `n_meas` |
| | `fitStatus` | `fit_status` |
| | `qoverp` | `q_over_p` |
| | `refLoc` | `ref_loc` |
| | `inputMeasurementsX`, `inputMeasurementsY` | `input_measurements_x`, `input_measurements_y` |
| | `fittedMeasurementsX`, `fittedMeasurementsY` | `fitted_measurements_x`, `fitted_measurements_y` |
| | `residualsX`, `residualsY` | `residuals_x`, `residuals_y` |
| `UBTHit`, `SBTHit`, `TimeDetHit`, `StrawTubesHit`, `CaloHit` | `recHit` | `rec_hit` |

`EventHeader` and `SimResult` kept their member names. Members not listed,
such as `vertex`, `momentum`, `energy`, `time` or `mothers`, are unchanged.
`TrackFitResult::time` kept its name, but 0.7.0 changed its meaning to the
smoothed time at the reference surface. The library reads it back as 0 from
files written by 0.6.0 or earlier, so a 0 there does not mean the stored time
was 0.

## Accessors in `SHiP::view`

| Old name | New name |
|----------|----------|
| `energyDeposit` | `energy_deposit` |
| `pathLength` | `path_length` |
| `ipPV` | `ip_pv` |
| `setEnergy` | `set_energy` |
| `setEnergyDeposit` | `set_energy_deposit` |
| `setPathLength` | `set_path_length` |
| `setIpPV` | `set_ip_pv` |
| `setTime` | `set_time` |
| `setVertex` | `set_vertex` |
| `setEndpoint` | `set_endpoint` |
| `setMomentum` | `set_momentum` |
| `setPosition` | `set_position` |

## Free functions

| Old name | New name |
|----------|----------|
| `quantityOf` | `quantity_of` |
| `vecOf` | `vec_of` |
| `fromSimHit` | `from_sim_hit` |
| `fromSimParticle` | `from_sim_particle` |
| `mothersAreConsistent` | `mothers_are_consistent` |
| `mothersArePopulated` | `mothers_are_populated` |

## Namespaces and CMake targets

| Old name | New name |
|----------|----------|
| `ship`, `ship::units`, `ship::view` | `SHiP`, `SHiP::units`, `SHiP::view` |
| `SHiP::SHiPDataModel` | `SHiP::DataModel` |
| `SHiP::SHiPUnits` | `SHiP::Units` |

0.6.0 kept the old namespace as an alias and the old targets as forwarding
targets. 0.7.0 removed both.
