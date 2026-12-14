/// Round-trip test: write every dictionary class to an RNTuple, read it back
/// and compare all members exactly. Returns non-zero on failure.
#include <cstdio>
#include <iostream>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "ROOT/RNTupleModel.hxx"
#include "ROOT/RNTupleReader.hxx"
#include "ROOT/RNTupleWriter.hxx"
#include "SHiP/EventHeader.hpp"
#include "SHiP/MCParticle.hpp"
#include "SHiP/RecParticle.hpp"
#include "SHiP/SimHit.hpp"
#include "SHiP/SimParticle.hpp"
#include "SHiP/SimResult.hpp"
#include "SHiP/detectors/CaloHit.hpp"
#include "test_utils.hpp"
namespace {
constexpr int kEntries = 2;
constexpr char const* kFileName = "test_rntuple_io_tmp.root";
bool writeFile() {
  auto model = ROOT::RNTupleModel::Create();
  auto const eventHeader = model->MakeField<SHiP::EventHeader>("event_header");
  auto const mcParticles =
      model->MakeField<std::vector<SHiP::MCParticle>>("mc_particles");
  auto const simHits = model->MakeField<std::vector<SHiP::SimHit>>("sim_hits");
  auto const simParticles =
      model->MakeField<std::vector<SHiP::SimParticle>>("sim_particles");
  auto const recParticles =
      model->MakeField<std::vector<SHiP::RecParticle>>("rec_particles");
  auto const simResult = model->MakeField<SHiP::SimResult>("sim_result");
  auto const caloHits =
      model->MakeField<std::vector<SHiP::CaloHit>>("calo_hits");
  auto writer =
      ROOT::RNTupleWriter::Recreate(std::move(model), "events", kFileName);
  if (!writer) {
    std::cout << "FAIL: cannot create RNTuple writer for " << kFileName << '\n';
    return false;
  }
  for (int entry = 0; entry < kEntries; ++entry) {
    *eventHeader = SHiP::EventHeader{.weight = 0.125 + entry,
                                     .original_event_id = 7000 + entry};
    *mcParticles = SHiP::test::makeMCParticles(entry);
    *simHits = SHiP::test::makeSimHits(entry);
    *simParticles = SHiP::test::makeSimParticles(entry);
    *recParticles = SHiP::test::makeRecParticles(entry);
    *simResult = SHiP::test::makeSimResult(entry);
    *caloHits = SHiP::test::makeCaloHits(entry);
    writer->Fill();
  }
  return true;
}
bool readAndCompare() {
  auto reader = ROOT::RNTupleReader::Open("events", kFileName);
  if (!reader) {
    std::cout << "FAIL: cannot open RNTuple 'events' in " << kFileName << '\n';
    return false;
  }
  if (reader->GetNEntries() != kEntries) {
    std::cout << "FAIL: expected " << kEntries << " entries, got "
              << reader->GetNEntries() << '\n';
    return false;
  }
  auto const& entry = reader->GetModel().GetDefaultEntry();
  auto const eventHeader = entry.GetPtr<SHiP::EventHeader>("event_header");
  auto const mcParticles =
      entry.GetPtr<std::vector<SHiP::MCParticle>>("mc_particles");
  auto const simHits = entry.GetPtr<std::vector<SHiP::SimHit>>("sim_hits");
  auto const simParticles =
      entry.GetPtr<std::vector<SHiP::SimParticle>>("sim_particles");
  auto const recParticles =
      entry.GetPtr<std::vector<SHiP::RecParticle>>("rec_particles");
  auto const simResult = entry.GetPtr<SHiP::SimResult>("sim_result");
  auto const caloHits = entry.GetPtr<std::vector<SHiP::CaloHit>>("calo_hits");
  bool ok = true;
  for (int i = 0; i < kEntries; ++i) {
    reader->LoadEntry(i);
    std::string const suffix = " (entry " + std::to_string(i) + ")";
    ok &= SHiP::test::check(
        "EventHeader round-trip" + suffix,
        SHiP::EventHeader{.weight = 0.125 + i, .original_event_id = 7000 + i},
        *eventHeader);
    ok &= SHiP::test::check("MCParticle round-trip" + suffix,
                            SHiP::test::makeMCParticles(i), *mcParticles);
    ok &= SHiP::test::check("MCParticle mothers" + suffix, true,
                            SHiP::mothers_are_populated(*mcParticles));
    ok &= SHiP::test::check("SimHit round-trip" + suffix,
                            SHiP::test::makeSimHits(i), *simHits);
    ok &= SHiP::test::check("SimParticle round-trip" + suffix,
                            SHiP::test::makeSimParticles(i), *simParticles);
    ok &= SHiP::test::check("RecParticle round-trip" + suffix,
                            SHiP::test::makeRecParticles(i), *recParticles);
    ok &= SHiP::test::check("SimResult round-trip" + suffix,
                            SHiP::test::makeSimResult(i), *simResult);
    ok &= SHiP::test::check("CaloHit round-trip" + suffix,
                            SHiP::test::makeCaloHits(i), *caloHits);
  }
  return ok;
}
}  // namespace
int main() {
  bool const ok = writeFile() && readAndCompare();
  std::remove(kFileName);
  std::cout << (ok ? "All RNTuple I/O tests passed"
                   : "RNTuple I/O tests FAILED")
            << '\n';
  return ok ? 0 : 1;
}
