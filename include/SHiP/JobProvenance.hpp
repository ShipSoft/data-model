#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace SHiP {

/// Version of the JobProvenance layout. Bump it in the same change as any
/// member added, and list the new members in the field list of
/// src/Provenance.cpp with the new version. Records of an older version read
/// with the newer members at their defaults. Records that claim a newer
/// version than the reader knows are refused rather than half-read. Removing,
/// renaming or retyping a member would break older files and needs a
/// migration in SHiP::io::read_provenance.
inline constexpr std::uint16_t kJobProvenanceSchemaVersion = 1;

/// How one job made an output file: one record per job.
///
/// Written by SHiP::io::write_provenance as one entry of the "provenance"
/// RNTuple, as flat top-level fields of standard types, so it needs no ROOT
/// dictionary and can be read without data-model (RDataFrame, uproot). hadd
/// concatenates the entries, so a merged file holds one record per input job,
/// and per-file quantities (event counts, PoT, sums of weights) must be summed
/// over the records, never read from "the" record. SHiP::io::sum_counts does
/// that.
///
/// Per-event information (weights, event numbers, originating event ids)
/// belongs in the event data, not here: multi-threaded writers store events in
/// completion order, so a range of entries is not a range of events.
struct JobProvenance {
  std::uint16_t schema_version{kJobProvenanceSchemaVersion};

  /// Random UUID of the job, generated when the record is made.
  std::string job_uuid;
  /// job_uuid of every job that produced an input of this one. The records
  /// of those jobs, and of their own ancestors, are copied into the
  /// "provenance_ancestors" RNTuple, so the file describes its full history.
  std::vector<std::string> parent_job_uuids;

  std::string producer;     ///< Application, e.g. "aegir", "Shannon", "Trout"
  std::string created_utc;  ///< ISO 8601, e.g. "2026-11-28T10:00:00Z"
  std::string host;

  /// Package name -> version, e.g. {"aegir", "0.6.0"}, {"root", "6.42/00"}.
  std::map<std::string, std::string> versions;

  /// The job configuration as the application received it (rendered
  /// jsonnet). Empty if the workflow did not pass it on.
  std::string config;

  /// Component -> seed actually used, including seeds drawn at random.
  std::map<std::string, std::uint64_t> seeds;

  /// Files the job read events from, as given in the configuration.
  std::vector<std::string> input_files;

  /// Other files the job depended on, by role: role -> path and role -> MD5
  /// of the content, e.g. {"geometry", ".../ship_geometry.db"}. Hash the
  /// geometry database, not the GDML, which is not reproducible byte for byte.
  std::map<std::string, std::string> external_files;
  std::map<std::string, std::string> external_md5;

  /// Event total the job was configured for, if known; n_events_processed
  /// falling short of it marks a job that stopped early.
  std::optional<std::uint64_t> n_events_requested;
  /// Events that reached the output module. Outputs written per data cell
  /// of another layer (e.g. spills) count those cells instead.
  std::uint64_t n_events_processed{0};
  /// Events written to the file (after any filtering).
  std::uint64_t n_events_written{0};

  /// Protons on target the written events correspond to, if known.
  std::optional<double> pot;
  /// Sum of event weights and of their squares over the written events.
  double sum_weights{0.0};
  double sum_weights2{0.0};

  bool operator==(JobProvenance const&) const = default;
};

}  // namespace SHiP
