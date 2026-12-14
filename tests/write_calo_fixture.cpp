/// Write a frozen CaloHit fixture (see tests/data/README.md).
///
/// One RNTuple `calo` with a `caloHits` field and SHiP::ref::kEntries entries.
/// It is kept apart from the reconstruction fixture so that CaloHit, the one
/// detector wrapper whose layout has grown beyond `rec_hit`, can be frozen at
/// the layout before that change without touching the other fixtures. Like
/// write_reference, it compiles against the headers of any tag from v0.3.0 on.
#include <iostream>
#include <memory>
#include <utility>
#include <vector>

#include "ROOT/RNTupleModel.hxx"
#include "ROOT/RNTupleWriter.hxx"
#include "reference_values.hpp"

int main(int argc, char* const* argv) {
  if (argc != 2) {
    std::cerr << "usage: write_calo_fixture <output.root>\n";
    return 64;
  }
  auto model = ROOT::RNTupleModel::Create();
  auto const caloHits =
      model->MakeField<std::vector<SHiP::CaloHit>>("caloHits");
  auto writer =
      ROOT::RNTupleWriter::Recreate(std::move(model), "calo", argv[1]);
  if (!writer) {
    std::cerr << "FAIL: cannot create RNTuple writer for " << argv[1] << '\n';
    return 1;
  }
  for (int entry = 0; entry < SHiP::ref::kEntries; ++entry) {
    *caloHits = SHiP::ref::makeCaloHits(entry);
    writer->Fill();
  }
  std::cout << "wrote " << SHiP::ref::kEntries << " entries to calo in "
            << argv[1] << '\n';
  return 0;
}
