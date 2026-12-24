/// Backward-compatibility test for the frozen reconstruction and CaloHit
/// fixtures: read one RNTuple of a fixture (`trackfits` or `wrappers` from the
/// reconstruction fixture, `calo` from the CaloHit fixture) with the current
/// library and compare against the recipe in reference_values.hpp. The third
/// argument is the fixture's writing version (`vX.Y.Z`), or `current` for a
/// file this build wrote (the round-trip tests). See tests/data/README.md.
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>
#include <string_view>
#include <system_error>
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

// In fixtures written before v0.7.0, members added in v0.7.0 must read back
// default-initialized, so mask them out of the expected values (as the mask
// table in test_read_reference.cpp does for the reference files). `time` is
// older, but its meaning changed in v0.7.0, so a read rule resets it to 0.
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

// Before v0.7.0, CaloHit held rec_hit only: every member added since must
// read back at its default, whatever the recipe now gives it.
void maskToFixture(std::vector<SHiP::CaloHit>& hits) {
  for (auto& h : hits) {
    h = SHiP::CaloHit{.rec_hit = h.rec_hit};
  }
}

template <typename T>
bool checkEntries(ROOT::RNTupleReader& reader, char const* field,
                  std::vector<T> (*make)(int), bool before_v070) {
  auto const value =
      reader.GetModel().GetDefaultEntry().GetPtr<std::vector<T>>(field);
  bool ok = true;
  for (int i = 0; i < SHiP::ref::kEntries; ++i) {
    reader.LoadEntry(i);
    auto expected = make(i);
    if (before_v070) {
      maskToFixture(expected);
    }
    ok &= SHiP::test::check(
        std::string(field) + " (entry " + std::to_string(i) + ")", true,
        expected == *value);
  }
  return ok;
}

// Parses `vX.Y.Z`; false if `arg` is not of that form.
bool parseVersion(std::string_view arg, std::tuple<int, int, int>& out) {
  if (!arg.starts_with('v')) {
    return false;
  }
  arg.remove_prefix(1);
  std::array<int, 3> parts{};
  for (std::size_t i = 0; i < parts.size(); ++i) {
    auto const [end, error] =
        std::from_chars(arg.data(), arg.data() + arg.size(), parts.at(i));
    if (error != std::errc{}) {
      return false;
    }
    arg.remove_prefix(static_cast<std::size_t>(end - arg.data()));
    if (i + 1 < parts.size()) {
      if (!arg.starts_with('.')) {
        return false;
      }
      arg.remove_prefix(1);
    }
  }
  if (!arg.empty()) {
    return false;
  }
  out = {parts[0], parts[1], parts[2]};
  return true;
}

}  // namespace

int main(int argc, char* const* argv) {
  if (argc != 4) {
    std::cerr << "usage: test_read_reco_fixture <fixture.root> "
                 "<trackfits|wrappers|calo> <vX.Y.Z|current>\n";
    return 64;
  }
  std::string const file = argv[1];
  std::string const ntuple = argv[2];
  std::string const writer = argv[3];
  // `current`: the file was written by this build (the round-trip tests), so
  // every member must read back with its value — nothing is masked.
  std::tuple<int, int, int> version{};
  if (writer != "current" && !parseVersion(writer, version)) {
    std::cerr << "FAIL: cannot parse version '" << writer << "'\n";
    return 64;
  }
  bool const before_v070 =
      writer != "current" && version < std::tuple<int, int, int>{0, 7, 0};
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
                      &SHiP::ref::makeTrackFitResults<>, before_v070);
  } else if (ntuple == "wrappers") {
    ok = checkEntries(*reader, "ubtHits", &SHiP::ref::makeUBTHits<>,
                      before_v070);
  } else {
    ok = checkEntries(*reader, "caloHits", &SHiP::ref::makeCaloHits<>,
                      before_v070);
  }
  std::cout << (ok ? "Compatibility read passed"
                   : "Compatibility read FAILED (see tests/data/README.md)")
            << " for " << ntuple << " (" << writer << ")\n";
  return ok ? 0 : 1;
}
