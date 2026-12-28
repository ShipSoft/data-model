/// Backward-compatibility test: read a frozen reference file written by an
/// older (or the current) version of the data model and compare against the
/// canonical value recipe, with expectations masked to the writing version
/// (members that did not exist on disk must read back default-initialized).
/// See tests/data/README.md for the compatibility policy.
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "ROOT/RNTupleReader.hxx"
#include "SHiP/EventHeader.hpp"
#include "SHiP/MCParticle.hpp"
#include "SHiP/RecParticle.hpp"
#include "SHiP/SimHit.hpp"
#include "SHiP/SimParticle.hpp"
#include "SHiP/SimResult.hpp"
#include "TError.h"
#include "reference_values.hpp"
#include "test_utils.hpp"

namespace {

/// Writing version of a reference file; "head" sorts after every release.
struct Version {
  int major{0};
  int minor{0};
  int patch{0};
  bool head{false};

  friend bool operator<(Version const& a, Version const& b) {
    if (a.head != b.head) {
      return b.head;
    }
    if (a.major != b.major) {
      return a.major < b.major;
    }
    if (a.minor != b.minor) {
      return a.minor < b.minor;
    }
    return a.patch < b.patch;
  }
  friend bool operator>=(Version const& a, Version const& b) {
    return !(a < b);
  }
};

constexpr Version kV030{.major = 0, .minor = 3, .patch = 0};
constexpr Version kV040{.major = 0, .minor = 4, .patch = 0};
constexpr Version kV050{.major = 0, .minor = 5, .patch = 0};
// First release with MCParticle/SimParticle `weight`.
constexpr Version kV070{.major = 0, .minor = 7, .patch = 0};

bool parseVersion(std::string_view arg, Version& out) {
  if (arg == "head") {
    out = Version{.major = 0, .minor = 0, .patch = 0, .head = true};
    return true;
  }
  int major = 0;
  int minor = 0;
  int patch = 0;
  if (std::sscanf(arg.data(), "v%d.%d.%d", &major, &minor, &patch) != 3) {
    return false;
  }
  out = Version{.major = major, .minor = minor, .patch = patch};
  return true;
}

}  // namespace

int main(int argc, char* const* argv) {
  if (argc != 3) {
    std::cerr << "usage: test_read_reference <reference.root> <version|head>\n";
    return 64;
  }
  std::string const file = argv[1];
  std::string const versionLabel = argv[2];
  Version version;
  if (!parseVersion(versionLabel, version)) {
    std::cerr << "FAIL: cannot parse version '" << versionLabel << "'\n";
    return 64;
  }

  // Turn a Fatal ROOT error into an ordinary failed test instead of an abort,
  // so ctest reports it with the message above rather than as a crash.
  SetErrorHandler(
      +[](int level, Bool_t, char const* location, char const* message) {
        DefaultErrorHandler(level, kFALSE, location, message);
        if (level >= kFatal) {
          std::cout << "FAIL: fatal ROOT error (see message above)\n";
          std::exit(1);
        }
      });

  // Open by path, as consumers do. That path once aborted on files written
  // by older class versions (root-project/root#23146, fixed in ROOT 6.42),
  // so the suite keeps exercising it. No imposed model: the model is built
  // from the on-disk descriptor and class fields are reconstructed from the
  // current dictionary, so automatic schema evolution maps on-disk members by
  // name and default-initializes members missing on disk.
  std::unique_ptr<ROOT::RNTupleReader> reader;
  try {
    reader = ROOT::RNTupleReader::Open("events", file);
  } catch (ROOT::RException const& e) {
    std::cout << "FAIL: cannot open RNTuple 'events' in " << file << ": "
              << e.what() << '\n';
    return 1;
  }
  auto const& desc = reader->GetDescriptor();

  // Structural expectations: top-level fields present iff the writing
  // version had them (also cross-checks the filename-derived version).
  bool const hasEventHeader =
      desc.FindFieldId("event_header") != ROOT::kInvalidDescriptorId;
  bool ok = SHiP::test::check("event_header present iff >= v0.4.0",
                              version >= kV040, hasEventHeader);
  for (auto const* name : {"mcParticles", "simHits", "simParticles",
                           "recParticles", "simResult"}) {
    ok &=
        SHiP::test::check(std::string(name) + " present", true,
                          desc.FindFieldId(name) != ROOT::kInvalidDescriptorId);
  }
  if (reader->GetNEntries() != SHiP::ref::kEntries) {
    std::cout << "FAIL: expected " << SHiP::ref::kEntries << " entries, got "
              << reader->GetNEntries() << '\n';
    return 1;
  }

  auto const& entry = reader->GetModel().GetDefaultEntry();
  std::shared_ptr<SHiP::EventHeader> eventHeader;
  if (hasEventHeader) {
    eventHeader = entry.GetPtr<SHiP::EventHeader>("event_header");
  }
  auto const mcParticles =
      entry.GetPtr<std::vector<SHiP::MCParticle>>("mcParticles");
  auto const simHits = entry.GetPtr<std::vector<SHiP::SimHit>>("simHits");
  auto const simParticles =
      entry.GetPtr<std::vector<SHiP::SimParticle>>("simParticles");
  auto const recParticles =
      entry.GetPtr<std::vector<SHiP::RecParticle>>("recParticles");
  auto const simResult = entry.GetPtr<SHiP::SimResult>("simResult");

  // Mask table: one entry per "member M introduced in version X" — members
  // that did not exist in the writing version must read back as defaults.
  auto const maskMCParticles = [&](std::vector<SHiP::MCParticle>& particles) {
    for (auto& p : particles) {
      if (version < kV050) {
        p.mothers.clear();
      }
      if (version < kV070) {
        p.weight = 1.0;
      }
    }
  };
  auto const maskSimParticles = [&](std::vector<SHiP::SimParticle>& particles) {
    if (version < kV070) {
      for (auto& p : particles) {
        p.weight = 1.0;
      }
    }
  };
  auto const maskSimHits = [&](std::vector<SHiP::SimHit>& hits) {
    if (version < kV040) {
      for (auto& h : hits) {
        h.geometry_node_id = 0;
      }
    }
  };
  auto const maskRecParticles = [&](std::vector<SHiP::RecParticle>& particles) {
    if (version < kV030) {
      for (auto& p : particles) {
        p.hits.clear();
      }
    }
  };

  // Every entry is read into vectors whose elements already hold values other
  // than the defaults in every member a file may lack. ROOT reuses such
  // elements without constructing them again, so a file without the member
  // reads back the default only if a read rule sets it.
  auto const poisonWeights = [](auto& particles, std::size_t size) {
    particles.assign(size, {});
    for (auto& p : particles) {
      p.weight = 42.0;
    }
  };
  auto const poisonMothers = [](std::vector<SHiP::MCParticle>& particles) {
    for (auto& p : particles) {
      p.mothers = {42};
    }
  };
  auto const poisonGeometryNodeIds = [](std::vector<SHiP::SimHit>& hits,
                                        std::size_t size) {
    hits.assign(size, {});
    for (auto& h : hits) {
      h.geometry_node_id = 42;
    }
  };
  auto const poisonHits = [](std::vector<SHiP::RecParticle>& particles,
                             std::size_t size) {
    particles.assign(size, {});
    for (auto& p : particles) {
      p.hits.assign(1, {});
    }
  };

  for (int i = 0; i < SHiP::ref::kEntries; ++i) {
    poisonWeights(*mcParticles, SHiP::ref::makeMCParticles(i).size());
    poisonMothers(*mcParticles);
    poisonWeights(*simParticles, SHiP::ref::makeSimParticles(i).size());
    poisonWeights(simResult->particles,
                  SHiP::ref::makeSimResult(i).particles.size());
    poisonGeometryNodeIds(*simHits, SHiP::ref::makeSimHits(i).size());
    poisonGeometryNodeIds(simResult->hits,
                          SHiP::ref::makeSimResult(i).hits.size());
    poisonHits(*recParticles, SHiP::ref::makeRecParticles(i).size());
    reader->LoadEntry(i);
    std::string const suffix =
        " (" + versionLabel + ", entry " + std::to_string(i) + ")";
    if (hasEventHeader) {
      ok &= SHiP::test::check("EventHeader" + suffix,
                              SHiP::ref::makeEventHeader(i), *eventHeader);
    }
    auto expectedMCParticles = SHiP::ref::makeMCParticles(i);
    maskMCParticles(expectedMCParticles);
    ok &= SHiP::test::check("MCParticle" + suffix, expectedMCParticles,
                            *mcParticles);
    // Files older than v0.5.0 have no `mothers` field, so they read back with
    // an empty list beside a valid motherId: consistent, but not populated.
    bool const mothersOk = version < kV050
                               ? SHiP::mothers_are_consistent(*mcParticles)
                               : SHiP::mothers_are_populated(*mcParticles);
    ok &= SHiP::test::check("MCParticle mothers" + suffix, true, mothersOk);

    auto expectedSimHits = SHiP::ref::makeSimHits(i);
    maskSimHits(expectedSimHits);
    ok &= SHiP::test::check("SimHit" + suffix, expectedSimHits, *simHits);

    auto expectedSimParticles = SHiP::ref::makeSimParticles(i);
    maskSimParticles(expectedSimParticles);
    ok &= SHiP::test::check("SimParticle" + suffix, expectedSimParticles,
                            *simParticles);

    auto expectedRecParticles = SHiP::ref::makeRecParticles(i);
    maskRecParticles(expectedRecParticles);
    ok &= SHiP::test::check("RecParticle" + suffix, expectedRecParticles,
                            *recParticles);

    auto expectedSimResult = SHiP::ref::makeSimResult(i);
    maskSimHits(expectedSimResult.hits);
    maskSimParticles(expectedSimResult.particles);
    ok &=
        SHiP::test::check("SimResult" + suffix, expectedSimResult, *simResult);
  }
  std::cout << (ok ? "Compatibility read passed"
                   : "Compatibility read FAILED (see tests/data/README.md)")
            << " for " << versionLabel << '\n';
  return ok ? 0 : 1;
}
