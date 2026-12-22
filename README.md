# SHiP Data Model

[![codecov](https://codecov.io/gh/ShipSoft/data-model/graph/badge.svg)](https://codecov.io/gh/ShipSoft/data-model)

Event data model for the SHiP experiment, providing C++ data classes with ROOT dictionary support.

## Documentation

- User documentation is on the [Data Model page](https://shipsoft.github.io/Documentation/data-model/) of the SHiP software documentation.
- An [automatic class reference](https://shipsoft.github.io/data-model/) is built using Doxygen from comments in the C++ code.

## Data classes

| Header | Class | Category |
|--------|-------|----------|
| `SHiP/EventHeader.hpp` | `SHiP::EventHeader` | Event metadata |
| `SHiP/MCParticle.hpp` | `SHiP::MCParticle` | MC / generation |
| `SHiP/SimHit.hpp` | `SHiP::SimHit` | Simulation |
| `SHiP/SimParticle.hpp` | `SHiP::SimParticle` | Simulation |
| `SHiP/SimResult.hpp` | `SHiP::SimResult` | Simulation |
| `SHiP/RecParticle.hpp` | `SHiP::RecParticle` | Reconstruction |

All classes are plain structs with default member initialisers. Store them with RNTuple. TTree is not supported: the I/O rules that keep older files readable are only tested on RNTuple, and ROOT reads some of them wrongly through TTree (see `tests/data/README.md`).

## Job provenance

`SHiP/JobProvenance.hpp` describes how one job made an output file: job UUID, parent jobs, producer, software versions, configuration, seeds, external files with their MD5, event counts, PoT and sums of weights. The `SHiP::DataModelIO` library (`SHiP/io/Provenance.hpp`) writes it next to the event data and reads it back. `hadd` keeps one record per input, so sum per-file quantities over the records with `SHiP::io::sum_counts`. See [`docs/provenance.md`](docs/provenance.md) for the layout, merging, schema versions and the planned move to RNTuple attributes.

## Building

```bash
cmake -B build
cmake --build build
```

## Installing

```bash
cmake --install build --prefix /your/install/prefix
```

Downstream packages consume this via CMake:

```cmake
find_package(SHiPDataModel REQUIRED)
target_link_libraries(your_target PRIVATE SHiP::DataModel)
# For job provenance I/O:
target_link_libraries(your_target PRIVATE SHiP::DataModelIO)
```

## Backward compatibility

Files written by released versions must stay readable: CI reads a frozen
reference RNTuple file per release (`tests/data/reference_v*.root`) with the
current code, and a committed schema snapshot fails CI on any schema change
until it is deliberately regenerated. See
[`tests/data/README.md`](tests/data/README.md) for the policy and what to do
when these tests fail.

0.6.0 renamed the members, accessors and free functions to snake_case. See
[`docs/upgrading-0.6.md`](docs/upgrading-0.6.md) for the full list of old and
new names, and for what tools that read files without the library see.

## Dependencies

- ROOT 6.42+ (Core, RIO), built with C++23 (`root_cxx_standard = "==23"` in
  conda). Older ROOT cannot apply the I/O rules that keep files from
  data-model 0.5 and earlier readable (see `tests/data/README.md`).

## Licence

LGPL-3.0-or-later. See `LICENSES/` for the full text.
