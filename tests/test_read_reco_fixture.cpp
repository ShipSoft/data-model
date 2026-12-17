/// Backward-compatibility test for the frozen reconstruction and CaloHit
/// fixtures: read one RNTuple of a fixture (`trackfits` or `wrappers` from the
/// reconstruction fixture, `calo` from the CaloHit fixture) with the current
/// library and compare against the recipe in reference_values.hpp. With
/// `current`, read a file this build wrote instead (the round-trip tests). See
/// tests/data/README.md.
#include <cstddef>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>
#include <tuple>
#include <vector>

#include "ROOT/RNTupleReader.hxx"
#include "SHiP/TrackFitResult.hpp"
#include "SHiP/detectors/CaloHit.hpp"
#include "SHiP/detectors/UBTHit.hpp"
#include "TError.h"
#include "reference_values.hpp"
#include "test_utils.hpp"

namespace {

// Neither class defines operator==, so compare member by member here.
auto members(SHiP::TrackFitResult const& f) {
  return std::tie(
      f.n_meas, f.fit_status, f.chi2, f.ndf, f.q_over_p, f.phi, f.theta, f.time,
      f.ref_loc, f.input_measurements_x, f.input_measurements_y,
      f.input_measurements_t, f.fitted_measurements_x, f.fitted_measurements_y,
      f.fitted_measurements_t, f.residuals_x, f.residuals_y, f.residuals_t);
}

bool same(std::vector<SHiP::TrackFitResult> const& a,
          std::vector<SHiP::TrackFitResult> const& b) {
  if (a.size() != b.size()) {
    return false;
  }
  for (std::size_t i = 0; i < a.size(); ++i) {
    if (members(a[i]) != members(b[i])) {
      return false;
    }
  }
  return true;
}

bool same(std::vector<SHiP::UBTHit> const& a,
          std::vector<SHiP::UBTHit> const& b) {
  if (a.size() != b.size()) {
    return false;
  }
  for (std::size_t i = 0; i < a.size(); ++i) {
    if (!(a[i].rec_hit == b[i].rec_hit)) {
      return false;
    }
  }
  return true;
}

// The fixtures were written by v0.5.0 and v0.6.0: members added since then
// (in v0.7.0) must read back default-initialized, so mask them out of the
// expected values (as the mask table in test_read_reference.cpp does for the
// reference files). `time` is older, but its meaning changed in v0.7.0, so a
// read rule resets it to 0.
void maskToFixture(std::vector<SHiP::TrackFitResult>& fits) {
  for (auto& f : fits) {
    f.time = 0;  // reset by the read rule in LinkDef.h
    // added in v0.7.0
    f.input_measurements_t.clear();
    f.fitted_measurements_t.clear();
    f.residuals_t.clear();
  }
}

void maskToFixture(std::vector<SHiP::UBTHit>& /*hits*/) {}

// The CaloHit fixture was written by v0.6.0, when CaloHit held rec_hit only:
// every member added since must read back at its default, whatever the
// recipe now gives it.
void maskToFixture(std::vector<SHiP::CaloHit>& hits) {
  for (auto& h : hits) {
    h = SHiP::CaloHit{.rec_hit = h.rec_hit};
  }
}

bool same(std::vector<SHiP::CaloHit> const& expected,
          std::vector<SHiP::CaloHit> const& actual) {
  return expected == actual;
}

template <typename T>
bool checkEntries(ROOT::RNTupleReader& reader, char const* field,
                  std::vector<T> (*make)(int), bool current) {
  auto const value =
      reader.GetModel().GetDefaultEntry().GetPtr<std::vector<T>>(field);
  bool ok = true;
  for (int i = 0; i < SHiP::ref::kEntries; ++i) {
    reader.LoadEntry(i);
    auto expected = make(i);
    if (!current) {
      maskToFixture(expected);
    }
    ok &= SHiP::test::check(
        std::string(field) + " (entry " + std::to_string(i) + ")", true,
        same(expected, *value));
  }
  return ok;
}

}  // namespace

int main(int argc, char* const* argv) {
  if (argc != 3 && argc != 4) {
    std::cerr << "usage: test_read_reco_fixture <fixture.root> "
                 "<trackfits|wrappers|calo> [current]\n";
    return 64;
  }
  std::string const file = argv[1];
  std::string const ntuple = argv[2];
  // `current`: the file was written by this build (the round-trip tests), so
  // every member must read back with its value — nothing is masked.
  bool const current = argc == 4 && std::string(argv[3]) == "current";
  if (argc == 4 && !current) {
    std::cerr << "FAIL: unknown option '" << argv[3] << "'\n";
    return 64;
  }
  if (ntuple != "trackfits" && ntuple != "wrappers" && ntuple != "calo") {
    std::cerr << "FAIL: unknown RNTuple '" << ntuple << "'\n";
    return 64;
  }

  // Turn a Fatal ROOT error into an ordinary failed test instead of an abort,
  // as in test_read_reference.cpp.
  SetErrorHandler(
      +[](int level, Bool_t, char const* location, char const* message) {
        DefaultErrorHandler(level, kFALSE, location, message);
        if (level >= kFatal) {
          std::cout << "FAIL: fatal ROOT error (see message above)\n";
          std::exit(1);
        }
      });

  // Open by path, as consumers do (see test_read_reference.cpp).
  std::unique_ptr<ROOT::RNTupleReader> reader;
  try {
    reader = ROOT::RNTupleReader::Open(ntuple, file);
  } catch (ROOT::RException const& e) {
    std::cout << "FAIL: cannot open RNTuple '" << ntuple << "' in " << file
              << ": " << e.what() << '\n';
    return 1;
  }
  if (reader->GetNEntries() != SHiP::ref::kEntries) {
    std::cout << "FAIL: expected " << SHiP::ref::kEntries << " entries, got "
              << reader->GetNEntries() << '\n';
    return 1;
  }

  bool ok = false;
  if (ntuple == "trackfits") {
    ok = checkEntries(*reader, "trackFitResults",
                      &SHiP::ref::makeTrackFitResults<>, current);
  } else if (ntuple == "wrappers") {
    ok = checkEntries(*reader, "ubtHits", &SHiP::ref::makeUBTHits<>, current);
  } else {
    ok = checkEntries(*reader, "caloHits", &SHiP::ref::makeCaloHits<>, current);
  }
  std::cout << (ok ? "Compatibility read passed"
                   : "Compatibility read FAILED (see tests/data/README.md)")
            << " for " << ntuple << '\n';
  return ok ? 0 : 1;
}
