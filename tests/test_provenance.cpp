/// Provenance records: written next to a parallel-written event RNTuple, read
/// back, merged the way hadd merges, and refused when the schema does not
/// match. Returns non-zero on failure.
#include <TFile.h>
#include <TFileMerger.h>

#include <ROOT/RNTupleFillContext.hxx>
#include <ROOT/RNTupleModel.hxx>
#include <ROOT/RNTupleParallelWriter.hxx>
#include <ROOT/RNTupleWriter.hxx>
#include <cstdint>
#include <exception>
#include <fstream>
#include <functional>
#include <iostream>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "SHiP/JobProvenance.hpp"
#include "SHiP/io/Provenance.hpp"

namespace {

bool check(std::string const& label, bool ok) {
  std::cout << label << ": " << (ok ? "PASS" : "FAIL") << '\n';
  return ok;
}

/// True if `action` throws, and its message contains `expected`.
bool throws(std::function<void()> const& action,
            std::string_view expected = {}) {
  try {
    action();
  } catch (std::exception const& e) {
    std::cout << "  (threw: " << e.what() << ")\n";
    return std::string_view{e.what()}.contains(expected);
  }
  return false;
}

// Appends an RNTuple with only `schema_version` and `job_uuid`, one entry,
// as hadd leaves it after merging files of different schema versions.
void append_partial(TFile& file, std::string_view name, std::uint16_t version) {
  auto model = ROOT::RNTupleModel::Create();
  *model->MakeField<std::uint16_t>("schema_version") = version;
  *model->MakeField<std::string>("job_uuid") = "x";
  auto writer = ROOT::RNTupleWriter::Append(std::move(model), name, file);
  writer->Fill();
  writer->CommitDataset();
}

// An "events" RNTuple written the way the applications write theirs: through
// RNTupleParallelWriter, committed and destroyed before provenance is added.
void write_events(std::string const& path, std::uint64_t n_events) {
  auto model = ROOT::RNTupleModel::CreateBare();
  model->MakeField<std::uint64_t>("event_number");
  auto writer =
      ROOT::RNTupleParallelWriter::Recreate(std::move(model), "events", path);
  auto context = writer->CreateFillContext();
  auto entry = context->CreateEntry();
  std::uint64_t number = 0;
  entry->BindRawPtr("event_number", &number);
  for (; number < n_events; ++number) {
    context->Fill(*entry);
  }
  context.reset();
  writer->CommitDataset();
}

SHiP::JobProvenance make_job(std::string producer, std::uint64_t written,
                             std::optional<double> pot) {
  auto job = SHiP::io::make_job_provenance(std::move(producer));
  job.versions.emplace("aegir", "0.6.0");
  job.config = R"({"driver": {"max": 10}})";
  job.seeds = {{"generator", 1234}, {"geant4", 5678}};
  job.external_files = {{"geometry", "/data/ship_geometry.db"}};
  job.external_md5 = {{"geometry", "0123456789abcdef0123456789abcdef"}};
  job.n_events_requested = written + 2;
  job.n_events_processed = written + 1;
  job.n_events_written = written;
  job.pot = pot;
  job.sum_weights = 0.5 * static_cast<double>(written);
  job.sum_weights2 = 0.25 * static_cast<double>(written);
  return job;
}

bool test_make_job_provenance() {
  auto const a = SHiP::io::make_job_provenance("aegir");
  auto const b = SHiP::io::make_job_provenance("aegir");
  bool ok = true;
  ok &= check("make_job_provenance: producer", a.producer == "aegir");
  ok &= check("make_job_provenance: uuid set and unique",
              a.job_uuid.size() == 36 && a.job_uuid != b.job_uuid);
  ok &= check("make_job_provenance: UTC timestamp",
              a.created_utc.size() == 20 && a.created_utc.back() == 'Z');
  ok &= check("make_job_provenance: ROOT and data-model versions",
              a.versions.contains("root") && a.versions.contains("data-model"));
  ok &= check("make_job_provenance: current schema version",
              a.schema_version == SHiP::kJobProvenanceSchemaVersion);
  return ok;
}

bool test_round_trip() {
  std::string const path = "test_provenance_roundtrip.root";
  write_events(path, 5);
  auto const job = make_job("Shannon", 5, std::nullopt);
  std::vector<SHiP::JobProvenance> const ancestors{make_job("aegir", 7, 1.0e6),
                                                   make_job("aegir", 3, 2.0e6)};
  SHiP::io::write_provenance(path, job, ancestors);

  auto const read = SHiP::io::read_provenance(path);
  bool ok = true;
  ok &= check("round trip: one job record",
              read.jobs.size() == 1 && read.jobs.front() == job);
  ok &= check("round trip: ancestors", read.ancestors == ancestors);

  std::unique_ptr<TFile> file{TFile::Open(path.c_str())};
  ok &= check("round trip: event data untouched",
              file && file->Get("events") != nullptr);
  return ok;
}

bool test_write_twice() {
  std::string const path = "test_provenance_twice.root";
  write_events(path, 1);
  auto const job = make_job("aegir", 1, std::nullopt);
  SHiP::io::write_provenance(path, job, {});
  bool ok = check("second write_provenance is refused",
                  throws(
                      [&path] {
                        SHiP::io::write_provenance(
                            path, make_job("aegir", 1, std::nullopt), {});
                      },
                      "already has 'provenance'"));
  auto const read = SHiP::io::read_provenance(path);
  ok &= check("second write leaves the first record alone",
              read.jobs.size() == 1 && read.jobs.front() == job);
  return ok;
}

bool test_incomplete() {
  // What a write_provenance failing between its two RNTuples would leave
  // without the rollback.
  std::string const path = "test_provenance_incomplete.root";
  write_events(path, 1);
  {
    std::unique_ptr<TFile> file{TFile::Open(path.c_str(), "UPDATE")};
    append_partial(*file, "provenance", SHiP::kJobProvenanceSchemaVersion);
  }
  return check("provenance without ancestors is refused",
               throws([&path] { (void)SHiP::io::read_provenance(path); },
                      "provenance is incomplete"));
}

bool test_no_provenance() {
  std::string const path = "test_provenance_absent.root";
  write_events(path, 2);
  auto const read = SHiP::io::read_provenance(path);
  return check("file without provenance reads as empty",
               read.jobs.empty() && read.ancestors.empty());
}

bool test_add_input() {
  auto const sim_a = make_job("aegir", 1, std::nullopt);
  auto const sim_b = make_job("aegir", 2, std::nullopt);
  auto const generator = make_job("EventCalc", 0, std::nullopt);
  // A merged sim file: two jobs, which share an upstream job.
  SHiP::io::FileProvenance const input{.jobs = {sim_a, sim_b},
                                       .ancestors = {generator}};

  auto job = make_job("Shannon", 3, std::nullopt);
  std::vector<SHiP::JobProvenance> ancestors;
  SHiP::io::add_input(job, ancestors, "sim.root", input);
  // The same sample read a second time adds the path but no duplicates.
  SHiP::io::add_input(job, ancestors, "sim.root", input);

  bool ok = true;
  ok &= check("add_input: parents are the input's jobs",
              job.parent_job_uuids ==
                  std::vector<std::string>{sim_a.job_uuid, sim_b.job_uuid});
  ok &= check("add_input: ancestors deduplicated",
              ancestors.size() == 3 && ancestors[0] == sim_a &&
                  ancestors[1] == sim_b && ancestors[2] == generator);
  ok &= check(
      "add_input: input files recorded",
      job.input_files == std::vector<std::string>{"sim.root", "sim.root"});
  return ok;
}

bool test_merge() {
  std::string const a = "test_provenance_merge_a.root";
  std::string const b = "test_provenance_merge_b.root";
  std::string const merged = "test_provenance_merged.root";
  write_events(a, 4);
  write_events(b, 6);
  auto const job_a = make_job("aegir", 4, 1.0e6);
  auto const job_b = make_job("aegir", 6, 3.0e6);
  SHiP::io::write_provenance(a, job_a, {});
  SHiP::io::write_provenance(b, job_b, {});

  TFileMerger merger{false};
  merger.SetPrintLevel(0);
  bool ok = merger.OutputFile(merged.c_str(), "RECREATE");
  ok &= merger.AddFile(a.c_str()) && merger.AddFile(b.c_str());
  ok &= merger.Merge();
  ok &= check("merge: TFileMerger succeeded", ok);

  auto const read = SHiP::io::read_provenance(merged);
  ok &= check(
      "merge: one record per input, in input order",
      read.jobs.size() == 2 && read.jobs[0] == job_a && read.jobs[1] == job_b);

  auto const totals = SHiP::io::sum_counts(read.jobs);
  ok &= check("merge: summed counts",
              totals.n_jobs == 2 && totals.n_events_written == 10 &&
                  totals.n_events_processed == 12 &&
                  totals.n_events_requested == 14 && totals.pot == 4.0e6 &&
                  totals.sum_weights == 5.0);

  auto partial = read.jobs;
  partial[1].pot.reset();
  ok &= check("sum_counts: pot unknown if any record lacks it",
              !SHiP::io::sum_counts(partial).pot.has_value());
  return ok;
}

bool test_schema_mismatch() {
  bool ok = true;

  // A "provenance" RNTuple lacking fields of the version its records claim.
  std::string const missing = "test_provenance_missing_field.root";
  write_events(missing, 1);
  {
    std::unique_ptr<TFile> file{TFile::Open(missing.c_str(), "UPDATE")};
    append_partial(*file, "provenance", SHiP::kJobProvenanceSchemaVersion);
    append_partial(*file, "provenance_ancestors",
                   SHiP::kJobProvenanceSchemaVersion);
  }
  ok &= check("missing field is refused",
              throws([&missing] { (void)SHiP::io::read_provenance(missing); },
                     "has no field 'parent_job_uuids'"));

  // Version 0 predates every field, so a max-only check would let the missing
  // fields through as defaults.
  std::string const zero = "test_provenance_version_zero.root";
  write_events(zero, 1);
  {
    std::unique_ptr<TFile> file{TFile::Open(zero.c_str(), "UPDATE")};
    append_partial(*file, "provenance", 0);
    append_partial(*file, "provenance_ancestors", 0);
  }
  ok &= check("schema version 0 is refused",
              throws([&zero] { (void)SHiP::io::read_provenance(zero); },
                     "unsupported schema version 0"));

  std::string const newer = "test_provenance_newer.root";
  write_events(newer, 1);
  auto job = make_job("aegir", 1, std::nullopt);
  job.schema_version = SHiP::kJobProvenanceSchemaVersion + 1;
  SHiP::io::write_provenance(newer, job, {});
  ok &= check("newer schema version is refused",
              throws([&newer] { (void)SHiP::io::read_provenance(newer); },
                     "newer than"));
  return ok;
}

bool test_file_md5() {
  std::string const path = "test_provenance_md5.txt";
  {
    std::ofstream out{path, std::ios::binary};
    out << "abc";
  }
  bool ok =
      check("file_md5 of \"abc\"",
            SHiP::io::file_md5(path) == "900150983cd24fb0d6963f7d28e17f72");
  ok &= check("file_md5 of a missing file throws",
              throws([] { (void)SHiP::io::file_md5("no_such_file.txt"); }));
  return ok;
}

}  // namespace

int main() {
  bool ok = true;
  ok &= test_make_job_provenance();
  ok &= test_round_trip();
  ok &= test_write_twice();
  ok &= test_incomplete();
  ok &= test_no_provenance();
  ok &= test_add_input();
  ok &= test_merge();
  ok &= test_schema_mismatch();
  ok &= test_file_md5();
  std::cout << (ok ? "ALL PASS" : "SOME FAILED") << '\n';
  return ok ? 0 : 1;
}
