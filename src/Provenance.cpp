#include "SHiP/io/Provenance.hpp"

#include <TFile.h>
#include <TMD5.h>
#include <TSystem.h>
#include <TUUID.h>

#include <ROOT/RNTuple.hxx>
#include <ROOT/RNTupleModel.hxx>
#include <ROOT/RNTupleReader.hxx>
#include <ROOT/RNTupleTypes.hxx>
#include <ROOT/RNTupleWriter.hxx>
#include <ROOT/RVersion.hxx>
#include <algorithm>
#include <array>
#include <cstddef>
#include <ctime>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#ifndef SHIP_DATAMODEL_VERSION
#error "SHIP_DATAMODEL_VERSION must be defined by the build"
#endif

namespace SHiP::io {

namespace {

// The one list of on-disk fields, in schema order: writing, reading and the
// required-field check all go through it. A new member goes here and into
// JobProvenance in the same change, with a kJobProvenanceSchemaVersion bump.
template <typename Record, typename F>
void visit_fields(Record& record, F const& visit) {
  visit("schema_version", record.schema_version);
  visit("job_uuid", record.job_uuid);
  visit("parent_job_uuids", record.parent_job_uuids);
  visit("producer", record.producer);
  visit("created_utc", record.created_utc);
  visit("host", record.host);
  visit("versions", record.versions);
  visit("config", record.config);
  visit("seeds", record.seeds);
  visit("input_files", record.input_files);
  visit("external_files", record.external_files);
  visit("external_md5", record.external_md5);
  visit("n_events_requested", record.n_events_requested);
  visit("n_events_processed", record.n_events_processed);
  visit("n_events_written", record.n_events_written);
  visit("pot", record.pot);
  visit("sum_weights", record.sum_weights);
  visit("sum_weights2", record.sum_weights2);
}

std::unique_ptr<ROOT::RNTupleModel> make_model() {
  auto model = ROOT::RNTupleModel::Create();
  JobProvenance prototype;
  visit_fields(prototype, [&model](std::string_view name, auto& member) {
    using T = std::remove_cvref_t<decltype(member)>;
    model->MakeField<T>(name);
  });
  return model;
}

void write_records(TFile& file, std::string_view name,
                   std::vector<JobProvenance> const& records) {
  auto writer = ROOT::RNTupleWriter::Append(make_model(), name, file);
  auto entry = writer->CreateEntry();
  JobProvenance row;
  visit_fields(row, [&entry](std::string_view field, auto& member) {
    entry->BindRawPtr(field, &member);
  });
  for (auto const& record : records) {
    row = record;
    writer->Fill(*entry);
  }
  // Destroying the writer commits the RNTuple and writes its anchor.
}

std::vector<JobProvenance> read_records(TFile& file, std::string_view name,
                                        std::string const& path) {
  std::unique_ptr<ROOT::RNTuple> const anchor{
      file.Get<ROOT::RNTuple>(std::string{name}.c_str())};
  if (!anchor) {
    return {};
  }
  auto reader = ROOT::RNTupleReader::Open(*anchor);

  // Every field of the current schema must be there. A file merged by hadd
  // from inputs of different schema versions can lose fields silently (the
  // default merging mode drops what the first input lacks), and reading the
  // rest would pass off defaults as data.
  auto const& descriptor = reader->GetDescriptor();
  JobProvenance probe;
  visit_fields(probe, [&](std::string_view field, auto& /*member*/) {
    if (descriptor.FindFieldId(field) == ROOT::kInvalidDescriptorId) {
      throw std::runtime_error{
          "SHiP::io::read_provenance: '" + std::string{name} + "' in '" + path +
          "' has no field '" + std::string{field} +
          "'; it was written with a different provenance schema, or merged "
          "from files of different schema versions"};
    }
  });

  auto entry = reader->CreateEntry();
  JobProvenance row;
  visit_fields(row, [&entry](std::string_view field, auto& member) {
    entry->BindRawPtr(field, &member);
  });

  std::vector<JobProvenance> records;
  records.reserve(reader->GetNEntries());
  for (auto const index : reader->GetEntryRange()) {
    reader->LoadEntry(index, *entry);
    if (row.schema_version > kJobProvenanceSchemaVersion) {
      throw std::runtime_error{
          "SHiP::io::read_provenance: '" + std::string{name} + "' in '" + path +
          "' entry " + std::to_string(index) + " has schema version " +
          std::to_string(row.schema_version) + ", newer than the " +
          std::to_string(kJobProvenanceSchemaVersion) +
          " this data-model knows"};
    }
    records.push_back(row);
  }
  return records;
}

std::unique_ptr<TFile> open_file(std::string const& path, char const* mode) {
  std::unique_ptr<TFile> file{TFile::Open(path.c_str(), mode)};
  if (!file || file->IsZombie()) {
    throw std::runtime_error{"SHiP::io: cannot open '" + path + "' (mode " +
                             mode + ")"};
  }
  return file;
}

// The current time as ISO 8601 UTC, e.g. "2026-11-28T10:00:00Z". Not built
// with <format>: its chrono support needs a newer libstdc++ at link time than
// some consumers' compilers ship, and every consumer links this library.
std::string utc_now() {
  std::time_t const now = std::time(nullptr);
  std::tm utc{};
  gmtime_r(&now, &utc);
  std::array<char, 32> buffer{};
  auto const length =
      std::strftime(buffer.data(), buffer.size(), "%Y-%m-%dT%H:%M:%SZ", &utc);
  return {buffer.data(), length};
}

}  // namespace

JobProvenance make_job_provenance(std::string producer) {
  JobProvenance job;
  job.job_uuid = TUUID{}.AsString();
  job.producer = std::move(producer);
  job.created_utc = utc_now();
  if (gSystem != nullptr) {
    job.host = gSystem->HostName();
  }
  job.versions.emplace("root", ROOT_RELEASE);
  job.versions.emplace("data-model", SHIP_DATAMODEL_VERSION);
  return job;
}

std::string file_md5(std::string const& path) {
  std::unique_ptr<TMD5> const digest{TMD5::FileChecksum(path.c_str())};
  if (!digest) {
    throw std::runtime_error{"SHiP::io::file_md5: cannot read '" + path + "'"};
  }
  return digest->AsString();
}

void add_input(JobProvenance& job, std::vector<JobProvenance>& ancestors,
               std::string const& input_path, FileProvenance const& input) {
  job.input_files.push_back(input_path);

  std::set<std::string> known;
  for (auto const& record : ancestors) {
    known.insert(record.job_uuid);
  }
  auto const append = [&](JobProvenance const& record) {
    if (known.insert(record.job_uuid).second) {
      ancestors.push_back(record);
    }
  };

  for (auto const& parent : input.jobs) {
    if (std::ranges::find(job.parent_job_uuids, parent.job_uuid) ==
        job.parent_job_uuids.end()) {
      job.parent_job_uuids.push_back(parent.job_uuid);
    }
    append(parent);
  }
  for (auto const& record : input.ancestors) {
    append(record);
  }
}

void write_provenance(std::string const& path, JobProvenance const& job,
                      std::vector<JobProvenance> const& ancestors) {
  auto file = open_file(path, "UPDATE");
  try {
    write_records(*file, kProvenanceNTuple, {job});
    // Written even when empty, so that every output has the same layout and
    // hadd never meets a file that lacks one of the two RNTuples.
    write_records(*file, kAncestorsNTuple, ancestors);
  } catch (std::exception const& e) {
    throw std::runtime_error{"SHiP::io::write_provenance: writing to '" + path +
                             "' failed: " + e.what()};
  }
  file->Close();
}

FileProvenance read_provenance(std::string const& path) {
  auto file = open_file(path, "READ");
  FileProvenance provenance;
  provenance.jobs = read_records(*file, kProvenanceNTuple, path);
  provenance.ancestors = read_records(*file, kAncestorsNTuple, path);
  return provenance;
}

ProvenanceTotals sum_counts(std::vector<JobProvenance> const& jobs) {
  ProvenanceTotals totals;
  totals.n_jobs = jobs.size();
  bool all_requested = !jobs.empty();
  bool all_pot = !jobs.empty();
  std::uint64_t requested = 0;
  double pot = 0.0;
  for (auto const& job : jobs) {
    totals.n_events_processed += job.n_events_processed;
    totals.n_events_written += job.n_events_written;
    totals.sum_weights += job.sum_weights;
    totals.sum_weights2 += job.sum_weights2;
    if (job.n_events_requested) {
      requested += *job.n_events_requested;
    } else {
      all_requested = false;
    }
    if (job.pot) {
      pot += *job.pot;
    } else {
      all_pot = false;
    }
  }
  if (all_requested) {
    totals.n_events_requested = requested;
  }
  if (all_pot) {
    totals.pot = pot;
  }
  return totals;
}

}  // namespace SHiP::io
