#pragma once

/// Reading and writing JobProvenance records (target SHiP::DataModelIO).
///
/// A file carries two RNTuples next to its event data:
///  - "provenance": one entry per job that wrote the file (one, or one per
///    input after hadd);
///  - "provenance_ancestors": the records of every job upstream of those,
///    copied from the input files, so the history survives without the
///    inputs or a catalogue.
/// Both use the same flat schema (see JobProvenance).

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "SHiP/JobProvenance.hpp"

namespace SHiP::io {

inline constexpr std::string_view kProvenanceNTuple = "provenance";
inline constexpr std::string_view kAncestorsNTuple = "provenance_ancestors";

/// The provenance found in one file.
struct FileProvenance {
  std::vector<JobProvenance> jobs;       ///< from "provenance"
  std::vector<JobProvenance> ancestors;  ///< from "provenance_ancestors"
};

/// A record for a new job: fresh job_uuid, created_utc, host, and the ROOT
/// and data-model versions. The caller fills in the rest.
JobProvenance make_job_provenance(std::string producer);

/// MD5 of a file's content as 32 hex digits; throws std::runtime_error if
/// the file cannot be read.
std::string file_md5(std::string const& path);

/// Records `input_path` as an input of `job`: adds it to job.input_files,
/// adds the job_uuid of every record in `input` to job.parent_job_uuids, and
/// appends those records and their ancestors to `ancestors`, skipping
/// job_uuids already there (one sample read twice, or a diamond in the
/// history).
void add_input(JobProvenance& job, std::vector<JobProvenance>& ancestors,
               std::string const& input_path, FileProvenance const& input);

/// Adds both RNTuples to the existing ROOT file at `path`.
///
/// Call it after the event data is committed and its writer destroyed: it
/// opens the file in UPDATE mode. A parallel writer still holding the file
/// would be overwritten. Throws std::runtime_error if the file already has
/// provenance, or if writing fails. On a failed write it removes what it
/// wrote, so the file is left without provenance rather than with half of
/// it; the caller should treat the output as failed.
void write_provenance(std::string const& path, JobProvenance const& job,
                      std::vector<JobProvenance> const& ancestors);

/// Reads both RNTuples. A file without provenance (older outputs) gives empty
/// lists. Records of an older schema version read with the fields added since
/// at their defaults. Throws std::runtime_error if the file has only one of
/// the two RNTuples, if a record has a newer schema_version than this library
/// knows, or if fields of the newest version among the records are missing,
/// which is what hadd can leave when it merges files of different schema
/// versions.
FileProvenance read_provenance(std::string const& path);

/// Per-file quantities summed over records (e.g. FileProvenance::jobs of a
/// merged file).
struct ProvenanceTotals {
  std::size_t n_jobs{0};
  /// Present only if every record has it.
  std::optional<std::uint64_t> n_events_requested;
  std::uint64_t n_events_processed{0};
  std::uint64_t n_events_written{0};
  /// Present only if every record has it.
  std::optional<double> pot;
  double sum_weights{0.0};
  double sum_weights2{0.0};
};

ProvenanceTotals sum_counts(std::vector<JobProvenance> const& jobs);

}  // namespace SHiP::io
