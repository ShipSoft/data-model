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
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <format>
#include <initializer_list>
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
// required-field check all go through it. Each field carries the schema
// version that introduced it. A new member goes here, with `since` set to the
// new version, and into JobProvenance in the same change, with a
// kJobProvenanceSchemaVersion bump. Records of an older version then read
// with the newer fields at their defaults.
constexpr std::uint16_t kOldestSchemaVersion = 1;

template <typename Record, typename F>
void visit_fields(Record& record, F const& visit) {
  visit("schema_version", record.schema_version, 1);
  visit("job_uuid", record.job_uuid, 1);
  visit("parent_job_uuids", record.parent_job_uuids, 1);
  visit("producer", record.producer, 1);
  visit("created_utc", record.created_utc, 1);
  visit("host", record.host, 1);
  visit("versions", record.versions, 1);
  visit("config", record.config, 1);
  visit("seeds", record.seeds, 1);
  visit("input_files", record.input_files, 1);
  visit("external_files", record.external_files, 1);
  visit("external_md5", record.external_md5, 1);
  visit("n_events_requested", record.n_events_requested, 1);
  visit("n_events_processed", record.n_events_processed, 1);
  visit("n_events_written", record.n_events_written, 1);
  visit("pot", record.pot, 1);
  visit("sum_weights", record.sum_weights, 1);
  visit("sum_weights2", record.sum_weights2, 1);
}

std::unique_ptr<ROOT::RNTupleModel> make_model() {
  auto model = ROOT::RNTupleModel::Create();
  JobProvenance prototype;
  visit_fields(prototype, [&model](std::string_view name, auto& member,
                                   std::uint16_t /*since*/) {
    using T = std::remove_cvref_t<decltype(member)>;
    model->MakeField<T>(name);
  });
  return model;
}

void write_records(TFile& file, std::string_view name,
                   std::vector<JobProvenance> const& records) {
  // Append adds a new RNTuple to the existing file; it never extends one.
  // write_provenance makes sure no RNTuple of this name exists yet.
  auto writer = ROOT::RNTupleWriter::Append(make_model(), name, file);
  auto entry = writer->CreateEntry();
  JobProvenance row;
  visit_fields(row, [&entry](std::string_view field, auto& member,
                             std::uint16_t /*since*/) {
    entry->BindRawPtr(field, &member);
  });
  for (auto const& record : records) {
    row = record;
    writer->Fill(*entry);
  }
  // Commit explicitly: the writer's destructor would only log a failure.
  writer->CommitDataset();
}

std::vector<JobProvenance> read_records(TFile& file, std::string_view name,
                                        std::string const& path) {
  std::unique_ptr<ROOT::RNTuple> const anchor{
      file.Get<ROOT::RNTuple>(std::string{name}.c_str())};
  if (!anchor) {
    return {};
  }
  auto reader = ROOT::RNTupleReader::Open(*anchor);

  auto const& descriptor = reader->GetDescriptor();
  auto const has_field = [&descriptor](std::string_view field) {
    return descriptor.FindFieldId(field) != ROOT::kInvalidDescriptorId;
  };
  auto const error = [&name, &path](std::string const& what) {
    return std::runtime_error{"SHiP::io::read_provenance: '" +
                              std::string{name} + "' in '" + path + "' " +
                              what};
  };

  // The newest version among the records decides which fields must be there.
  // A record of an older version reads the fields added since at their
  // defaults. A missing field that the version should have is an error: hadd
  // drops fields that the first input lacks when it merges files of different
  // versions, and reading the rest would pass off defaults as data.
  if (!has_field("schema_version")) {
    throw error("has no field 'schema_version'");
  }
  // Each record is checked on its own: a record of version 0 next to one of
  // version 1 would otherwise pass, with its missing fields read as defaults.
  // An empty RNTuple keeps version 0 and has no records to default.
  std::uint16_t version = 0;
  {
    auto view = reader->GetView<std::uint16_t>("schema_version");
    for (auto const index : reader->GetEntryRange()) {
      auto const record_version = view(index);
      if (record_version < kOldestSchemaVersion) {
        throw error("has a record of unsupported schema version " +
                    std::to_string(record_version));
      }
      if (record_version > kJobProvenanceSchemaVersion) {
        throw error("has records of schema version " +
                    std::to_string(record_version) + ", newer than the " +
                    std::to_string(kJobProvenanceSchemaVersion) +
                    " this data-model knows");
      }
      version = std::max(version, record_version);
    }
  }

  auto entry = reader->CreateEntry();
  JobProvenance row;
  visit_fields(row, [&](std::string_view field, auto& member,
                        std::uint16_t since) {
    if (has_field(field)) {
      entry->BindRawPtr(field, &member);
    } else if (since <= version) {
      throw error("has no field '" + std::string{field} +
                  "' of schema version " + std::to_string(version) +
                  "; it was merged from files of different schema versions, "
                  "or written with a broken schema");
    }
  });

  std::vector<JobProvenance> records;
  records.reserve(reader->GetNEntries());
  for (auto const index : reader->GetEntryRange()) {
    reader->LoadEntry(index, *entry);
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

}  // namespace

JobProvenance make_job_provenance(std::string producer) {
  JobProvenance job;
  job.job_uuid = TUUID{}.AsString();
  job.producer = std::move(producer);
  job.created_utc =
      std::format("{:%FT%TZ}", std::chrono::floor<std::chrono::seconds>(
                                   std::chrono::system_clock::now()));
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
  // Checked before writing anything, so that a failure below never removes
  // records that were already there.
  for (auto const name : {kProvenanceNTuple, kAncestorsNTuple}) {
    if (file->GetKey(std::string{name}.c_str()) != nullptr) {
      throw std::runtime_error{"SHiP::io::write_provenance: '" + path +
                               "' already has '" + std::string{name} + "'"};
    }
  }
  try {
    write_records(*file, kProvenanceNTuple, {job});
    // Written even when empty, so that every output has the same layout and
    // hadd never meets a file that lacks one of the two RNTuples.
    write_records(*file, kAncestorsNTuple, ancestors);
  } catch (std::exception const& e) {
    // Two RNTuples cannot be committed atomically. Remove whatever got
    // written, so the file reads as having no provenance instead of half of
    // it; read_provenance refuses a file with only one of the two.
    for (auto const name : {kProvenanceNTuple, kAncestorsNTuple}) {
      file->Delete((std::string{name} + ";*").c_str());
    }
    throw std::runtime_error{"SHiP::io::write_provenance: writing to '" + path +
                             "' failed: " + e.what()};
  }
  // Close writes the keys list and the header, and reports a failure there
  // only through kWriteError.
  file->Close();
  if (file->TestBit(TFile::kWriteError)) {
    throw std::runtime_error{"SHiP::io::write_provenance: writing to '" + path +
                             "' failed when closing the file"};
  }
}

FileProvenance read_provenance(std::string const& path) {
  auto file = open_file(path, "READ");
  bool const has_jobs =
      file->GetKey(std::string{kProvenanceNTuple}.c_str()) != nullptr;
  bool const has_ancestors =
      file->GetKey(std::string{kAncestorsNTuple}.c_str()) != nullptr;
  if (has_jobs != has_ancestors) {
    throw std::runtime_error{
        "SHiP::io::read_provenance: '" + path + "' has '" +
        std::string{has_jobs ? kProvenanceNTuple : kAncestorsNTuple} +
        "' but not '" +
        std::string{has_jobs ? kAncestorsNTuple : kProvenanceNTuple} +
        "'; its provenance is incomplete"};
  }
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
