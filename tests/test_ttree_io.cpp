/// Round-trip test: write every dictionary class to a TTree branch, read it
/// back and compare all members exactly. Returns non-zero on failure.

#include <TClass.h>
#include <TFile.h>
#include <TTree.h>

#include <cstdio>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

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
constexpr char const* kFileName = "test_ttree_io_tmp.root";

bool checkDictionaries() {
  bool ok = true;
  for (auto const* name :
       {"SHiP::EventHeader", "SHiP::MCParticle", "SHiP::SimHit",
        "SHiP::SimParticle", "SHiP::SimResult", "SHiP::RecParticle",
        "SHiP::CaloHit", "std::vector<SHiP::MCParticle>",
        "std::vector<SHiP::SimHit>", "std::vector<SHiP::SimParticle>",
        "std::vector<SHiP::RecParticle>", "std::vector<SHiP::CaloHit>"}) {
    if (TClass::GetClass(name) == nullptr) {
      std::cout << "dictionary for " << name
                << ": FAIL (TClass::GetClass is null)\n";
      ok = false;
    } else {
      std::cout << "dictionary for " << name << ": PASS\n";
    }
  }
  return ok;
}

bool writeFile() {
  TFile file(kFileName, "RECREATE");
  if (file.IsZombie()) {
    std::cout << "FAIL: cannot create " << kFileName << '\n';
    return false;
  }
  TTree tree("events", "SHiP data model I/O test");

  SHiP::EventHeader eventHeader;
  std::vector<SHiP::MCParticle> mcParticles;
  std::vector<SHiP::SimHit> simHits;
  std::vector<SHiP::SimParticle> simParticles;
  std::vector<SHiP::RecParticle> recParticles;
  SHiP::SimResult simResult;
  std::vector<SHiP::CaloHit> caloHits;

  tree.Branch("event_header", &eventHeader);
  tree.Branch("mc_particles", &mcParticles);
  tree.Branch("sim_hits", &simHits);
  tree.Branch("sim_particles", &simParticles);
  tree.Branch("rec_particles", &recParticles);
  tree.Branch("sim_result", &simResult);
  tree.Branch("calo_hits", &caloHits);

  for (int entry = 0; entry < kEntries; ++entry) {
    eventHeader = SHiP::EventHeader{.weight = 0.125 + entry,
                                    .original_event_id = 7000 + entry};
    mcParticles = SHiP::test::makeMCParticles(entry);
    simHits = SHiP::test::makeSimHits(entry);
    simParticles = SHiP::test::makeSimParticles(entry);
    recParticles = SHiP::test::makeRecParticles(entry);
    simResult = SHiP::test::makeSimResult(entry);
    caloHits = SHiP::test::makeCaloHits(entry);
    tree.Fill();
  }
  file.Write();
  return true;
}

bool readAndCompare() {
  TFile file(kFileName, "READ");
  if (file.IsZombie()) {
    std::cout << "FAIL: cannot open " << kFileName << '\n';
    return false;
  }
  auto* tree = file.Get<TTree>("events");
  if (tree == nullptr) {
    std::cout << "FAIL: tree 'events' not found\n";
    return false;
  }
  if (tree->GetEntries() != kEntries) {
    std::cout << "FAIL: expected " << kEntries << " entries, got "
              << tree->GetEntries() << '\n';
    return false;
  }

  auto* eventHeader = new SHiP::EventHeader();
  auto* mcParticles = new std::vector<SHiP::MCParticle>();
  auto* simHits = new std::vector<SHiP::SimHit>();
  auto* simParticles = new std::vector<SHiP::SimParticle>();
  auto* recParticles = new std::vector<SHiP::RecParticle>();
  auto* simResult = new SHiP::SimResult();

  tree->SetBranchAddress("event_header", &eventHeader);
  tree->SetBranchAddress("mc_particles", &mcParticles);
  tree->SetBranchAddress("sim_hits", &simHits);
  tree->SetBranchAddress("sim_particles", &simParticles);
  tree->SetBranchAddress("rec_particles", &recParticles);
  tree->SetBranchAddress("sim_result", &simResult);

  bool ok = true;
  for (int entry = 0; entry < kEntries; ++entry) {
    tree->GetEntry(entry);
    std::string const suffix = " (entry " + std::to_string(entry) + ")";
    ok &=
        SHiP::test::check("EventHeader round-trip" + suffix,
                          SHiP::EventHeader{.weight = 0.125 + entry,
                                            .original_event_id = 7000 + entry},
                          *eventHeader);
    ok &= SHiP::test::check("MCParticle round-trip" + suffix,
                            SHiP::test::makeMCParticles(entry), *mcParticles);
    ok &= SHiP::test::check("MCParticle mothers" + suffix, true,
                            SHiP::mothers_are_populated(*mcParticles));
    ok &= SHiP::test::check("SimHit round-trip" + suffix,
                            SHiP::test::makeSimHits(entry), *simHits);
    ok &= SHiP::test::check("SimParticle round-trip" + suffix,
                            SHiP::test::makeSimParticles(entry), *simParticles);
    ok &= SHiP::test::check("RecParticle round-trip" + suffix,
                            SHiP::test::makeRecParticles(entry), *recParticles);
    ok &= SHiP::test::check("SimResult round-trip" + suffix,
                            SHiP::test::makeSimResult(entry), *simResult);
  }

  tree->ResetBranchAddresses();
  delete eventHeader;
  delete mcParticles;
  delete simHits;
  delete simParticles;
  delete recParticles;
  delete simResult;
  return ok;
}

/// CaloHits get their own read, which keeps readAndCompare within
/// clang-tidy's function-size threshold.
bool readAndCompareCaloHits() {
  TFile file(kFileName, "READ");
  auto* tree = file.IsZombie() ? nullptr : file.Get<TTree>("events");
  if (tree == nullptr) {
    std::cout << "FAIL: tree 'events' not found in " << kFileName << '\n';
    return false;
  }
  // Read calo_hits only; the wildcard also enables its split sub-branches.
  tree->SetBranchStatus("*", false);
  tree->SetBranchStatus("calo_hits*", true);
  auto* caloHits = new std::vector<SHiP::CaloHit>();
  tree->SetBranchAddress("calo_hits", &caloHits);

  bool ok = true;
  for (int entry = 0; entry < kEntries; ++entry) {
    tree->GetEntry(entry);
    ok &= SHiP::test::check(
        "CaloHit round-trip (entry " + std::to_string(entry) + ")",
        SHiP::test::makeCaloHits(entry), *caloHits);
  }

  tree->ResetBranchAddresses();
  delete caloHits;
  return ok;
}

}  // namespace

int main() {
  bool ok = checkDictionaries();
  ok &= writeFile() && readAndCompare();
  ok &= readAndCompareCaloHits();
  std::remove(kFileName);

  std::cout << (ok ? "All TTree I/O tests passed" : "TTree I/O tests FAILED")
            << '\n';
  return ok ? 0 : 1;
}
