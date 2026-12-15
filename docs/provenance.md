# Job provenance

Every output file of the simulation chain (aegir, Shannon, Trout) records how it was made in a `SHiP::JobProvenance` record (`include/SHiP/JobProvenance.hpp`), written and read through `SHiP::DataModelIO` (`include/SHiP/io/Provenance.hpp`).

## Storage today

The records sit next to the event data as two RNTuples:

| RNTuple | Entries |
|---------|---------|
| `provenance` | one per job that wrote the file |
| `provenance_ancestors` | the records of every upstream job, copied from the inputs |

Each record has a `job_uuid` and the `parent_job_uuids` of the jobs whose outputs it read, so the records of a file form the graph of its history. `SHiP::io::add_input` builds it: it adds an input's jobs as parents and its records and ancestors to the new file's ancestors, without duplicates.

The fields are flat and of standard types, one RNTuple field per member, so RDataFrame and uproot read them without data-model. The exceptions are `n_events_requested` and `pot`, which are `std::optional` and which RDataFrame cannot read. In C++ or PyROOT, use `SHiP::io::read_provenance`.

The application writes the records once the event data is committed and its writer destroyed: it reopens the file and adds both RNTuples (`SHiP::io::write_provenance`). The counts are then final, and the event writers need no changes.

`write_provenance` refuses a file that already has provenance. The two RNTuples cannot be committed atomically, so if writing one of them fails, it removes what it wrote and throws; the job should then count as failed. `read_provenance` refuses a file that has only one of the two.

### Merging

`hadd` concatenates the entries, so a merged file has one `provenance` entry per input job, in input order. Per-file quantities (event counts, PoT, sums of weights) are therefore summed over the entries (`SHiP::io::sum_counts`), never read from a single entry.

`hadd` skips an input without a `provenance` RNTuple and still merges its events, so the sums then fall short. The result of such a merge still has records, so checking that each input has one is not enough when inputs are themselves merges. Before merging, check that each input's summed `n_events_written` (`SHiP::io::sum_counts` over `read_provenance(input).jobs`) equals its number of events. This holds for the output of a single job and for a complete earlier merge, and fails for any file that lost a record. In the merged file, events beyond the summed `n_events_written` point to such an input.

The events of the merged file are concatenated in the same order. With every input carrying exactly one record, the entries written by the i-th job are the `n_events_written` entries that follow those of the jobs before it. Nothing checks this today; the attribute layout below would record it explicitly.

### Schema versions

`schema_version` is bumped whenever a field is added, and the field list in `src/Provenance.cpp` records the version that introduced each field. `read_provenance` reads records of older versions with the fields added since at their defaults, so files written before a schema change stay readable after it. It refuses records newer than it knows. Removing, renaming or retyping a field would break this and needs an explicit migration in the reader.

Merging files of different schema versions with `hadd` is not supported. Its default merging mode drops the fields the first input lacks, or refuses the merge, depending on the order of the inputs. `read_provenance` checks the fields against the newest version among the records, so a merge that lost fields is reported as an error rather than read as defaults.

## Moving to RNTuple attributes

RNTuple attribute sets (ROOT 6.42) are the natural home for this record. An attribute set is a small RNTuple with its own schema, linked from the footer of the RNTuple it describes, whose entries each cover a range of that RNTuple's entries. `hadd` merges them and shifts the ranges. We do not use them yet: none of our writers can create them (see the prerequisites below).

### Target layout

- One attribute set `provenance` on each event RNTuple, with the `JobProvenance` record as its model, unchanged. A job writes one entry covering all its entries. After `hadd`, each input's entry still covers that input's events, so a merged file says which job wrote which events, which the current layout cannot.
- The ancestors stay in the `provenance_ancestors` RNTuple, or move to a second attribute set whose entries cover no entries. Either works, because they describe jobs that did not write this file.
- Shannon and Trout write several RNTuples per file (one per hit collection). Each carries its own copy of the attribute set, so a reader of one collection needs nothing else from the file.

### What stays the same

- `SHiP::JobProvenance`, its fields and `schema_version`. An attribute set's schema is an RNTuple model, so the same field list (`visit_fields` in `src/Provenance.cpp`) builds both.
- `read_provenance`, `sum_counts` and `add_input`. During the transition `read_provenance` looks for the attribute set first and falls back to the `provenance` RNTuple, so code that reads provenance does not change, and old files stay readable.

### What changes

- An attribute set is created from the live writer and committed with it: it cannot be added to a committed RNTuple. The applications would write the record just before `CommitDataset()`, when the counts are already final, instead of reopening the file afterwards. The record also moves from the end-of-job file handling into the event writers.
- Files gain no `provenance` key. Tools that look for that RNTuple (uproot, scripts) have to read the attribute set instead, and RDataFrame cannot read it at all (see below).
- Before every site and analysis environment has a ROOT that merges attribute sets, a `hadd` with an older ROOT silently drops them. The migration therefore has to wait until those versions are gone, or the applications write both layouts for a while.

### Prerequisites in ROOT

Checked against 6.42.00:

1. `RNTupleParallelWriter`, which all three applications use, has no `CreateAttributeSet`: committing attribute sets is not implemented for parallel writing.
2. 6.42 logs a warning that attributes are experimental, and may not be readable in future, on every write and read.
3. `hadd` and `TFileMerger` of 6.36 and 6.40 drop the attribute sets of a 6.42 file without an error.
4. RDataFrame has no access to attribute sets.

Items 1 and 2 block the migration. Item 3 sets how long both layouts would have to be written. Item 4 matters for analysis scripts, which read the current layout through RDataFrame.
