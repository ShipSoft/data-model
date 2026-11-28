# SHiP Data Model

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

All classes are plain structs with default member initialisers, suitable for ROOT I/O via RNTuple or TTree.

## Job provenance

`SHiP/JobProvenance.hpp` describes how one job made an output file: job UUID, parent jobs, producer, software versions, configuration, seeds, external files with their MD5, event counts, PoT and sums of weights. The `SHiP::DataModelIO` library (`SHiP/io/Provenance.hpp`) writes it next to the event data as two RNTuples:

- `provenance`: one entry per job that wrote the file;
- `provenance_ancestors`: the records of every upstream job, copied from the inputs with `SHiP::io::add_input`, so the file keeps its history.

Call `SHiP::io::write_provenance` after the event data is committed and its writer destroyed, and read it back with `SHiP::io::read_provenance`.

`hadd` keeps one entry per input file, so per-file quantities must be summed over the entries (`SHiP::io::sum_counts`). Never read them from a single entry. Files whose records have different schema versions should not be merged with `hadd`: the default merging mode then drops or refuses fields, and `read_provenance` reports such a file as an error instead of returning defaults.

The records are flat fields of standard types, so RDataFrame and uproot read them without this package, except the two `std::optional` fields (`n_events_requested`, `pot`), which RDataFrame cannot read.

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

## Dependencies

- ROOT 6.40+ (Core, RIO), built with C++23 (`root_cxx_standard = "==23"` in
  conda). Reading files written before v0.5.0 needs ROOT 6.42+ (see
  `tests/data/README.md`).

## Licence

LGPL-3.0-or-later. See `LICENSES/` for the full text.
