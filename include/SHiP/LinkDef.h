// Dictionary selection for the SHiP data model.
//
// Every persistent class carries an explicit version via
// `options=version(N)`. Versions give the I/O customization rules a linear
// history to select on, and ROOT before 6.42 misapplied the rules to
// unversioned classes (root-project/root#23146). Declaring it here rather
// than with ClassDef keeps the data-model headers free of any ROOT
// dependency. Bump the version in the same change as any layout
// modification (member added/removed/renamed/retyped).
//
// Member comments must not start with `[` (after `//` or `///<`): ROOT reads
// that as an array dimension and folds it into the class checksum, so units
// go at the end ("///< smoothed time [ns]").
//
// Numbering starts at 2: rootcling already emits 1 for classes without
// ClassDef, and TClass reports that back as -1, so `version(1)` is
// indistinguishable from no version at all.
//
// Version history: 2 = the camelCase layout, released as v0.5.0; 3 = that
// layout plus `mothers` for MCParticle, also v0.5.0; 3 = the snake_case
// layout of every class with a renamed member, except MCParticle, which
// takes 4 because 3 is already spent on it. EventHeader and SimResult had
// no member renamed, keep their v0.5.0 layout and checksum, and stay at 2.
// 4 = CaloHit with its SiPM channel members (after v0.6.0).
// 5 for MCParticle and 4 for SimParticle = the snake_case layout plus
// `weight`.
// 4 = TrackFitResult with per-state times (`input_measurements_t`,
// `fitted_measurements_t`, `residuals_t`) and `time` redefined as the
// smoothed time at the reference surface (after v0.6.0); files written
// before then have `time` reset on read (see its rules below).
//
// The `#pragma read` rules below keep files written before the snake_case
// field renames (data-model <= v0.5.0) readable: each rule maps an on-disk
// camelCase member to its renamed in-memory member. The rules are scoped
// to the checksums of the historical class layouts (TClass::GetCheckSum,
// taken from tests/data/schema_snapshot.txt as of v0.5.0 and from the
// frozen reference files for earlier layouts) so they are only considered
// for matching on-disk data; version matching cannot be used because the
// pre-v0.5.0 structs were unversioned and report class version -1.
// Checksums do not depend on the class version, so one list of checksums
// per class covers every camelCase era of it, unversioned and versioned
// alike. If a class layout gains another era, append its checksum to the
// rule list. The compat suite (tests/data/README.md) checks every list:
// compat_read_v0.1.0..v0.4.0 cover the pre-v0.5.0 checksums (MCParticle
// 0x1717705a, SimHit 0xcd9e29be, RecParticle 0x7abee759), and
// compat_read_v0.5.0 and the reco fixture cover the v0.5.0 ones.
//
// The rules need ROOT 6.42 or later (root-project/root#23196). ROOT 6.40
// applied them only to data written by versioned classes, and only when the
// reader had opened the file through TFile first; opening an RNTuple by
// path aborted in RFieldMeta.cxx. 6.42 handles versioned and unversioned
// data, whether or not the file was opened through TFile, which is why
// pixi.toml requires it.
//
// Only RNTuple is supported for SHiP data. The rules are written and tested
// for the RNTuple path; on the TTree path ROOT 6.42 still misreads rules
// with an object-typed source (the wrapper rules below), so camelCase data
// must not be read through TTree.

#ifdef __CLING__
#pragma link off all globals;
#pragma link off all classes;
#pragma link off all functions;

// Job provenance (SHiP/JobProvenance.hpp, written by SHiP::DataModelIO). The
// record itself has no dictionary entry: it is written as flat fields of
// standard types. RNTuple needs a collection proxy for its map fields,
// though, and only a dictionary provides one in compiled code.
#pragma link C++ class std::map<std::string, std::string>+;
#pragma link C++ class std::map<std::string, std::uint64_t>+;

// Event metadata
#pragma link C++ options=version(2) class SHiP::EventHeader+;

// MC / generation
#pragma link C++ options=version(5) class SHiP::MCParticle+;
#pragma link C++ class std::vector<SHiP::MCParticle>+;
// MCParticle layout eras: v0.1.0-v0.4.0 = 387412058 (0x1717705a),
//                         v0.5.0 (adds mothers) = 1568762686 (0x5d816b3e),
//                         v0.6.0 (snake_case) = 147975996 (0x8d1ef3c)
#pragma read sourceClass="SHiP::MCParticle" targetClass="SHiP::MCParticle" checksum="[387412058,1568762686]" source="std::int32_t pdgCode; std::int32_t motherId" target="pdg_code,mother_id" code="{ pdg_code = onfile.pdgCode; mother_id = onfile.motherId; }"
// `weight` did not exist in any of these layouts and must read back as 1.
// This rule sets it: ROOT reuses the elements of a std::vector it reads into
// without constructing them again, so a member missing on disk would keep
// whatever an element held before (a weight from an earlier entry or file).
#pragma read sourceClass="SHiP::MCParticle" targetClass="SHiP::MCParticle" checksum="[387412058,1568762686,147975996]" source="" target="weight" code="{ weight = 1.0; }"
// `mothers` did not exist before v0.5.0 and must read back empty, for the same
// reason.
#pragma read sourceClass="SHiP::MCParticle" targetClass="SHiP::MCParticle" checksum="[387412058]" source="" target="mothers" code="{ mothers.clear(); }"

// Simulation
#pragma link C++ options=version(3) class SHiP::SimHit+;
#pragma link C++ options=version(4) class SHiP::SimParticle+;
#pragma link C++ options=version(2) class SHiP::SimResult+;
#pragma link C++ class std::vector<SHiP::SimHit>+;
#pragma link C++ class std::vector<SHiP::SimParticle>+;
// SimHit layout eras: v0.1.0-v0.3.0 = 3449694654 (0xcd9e29be),
//                     v0.4.0-v0.5.0 (adds geometryNodeId) = 3911017334 (0xe91d6376)
#pragma read sourceClass="SHiP::SimHit" targetClass="SHiP::SimHit" checksum="[3449694654,3911017334]" source="std::int32_t detectorId; std::int32_t trackId; std::int32_t pdgCode; double energyDeposit; double pathLength" target="detector_id,track_id,pdg_code,energy_deposit,path_length" code="{ detector_id = onfile.detectorId; track_id = onfile.trackId; pdg_code = onfile.pdgCode; energy_deposit = onfile.energyDeposit; path_length = onfile.pathLength; }"
#pragma read sourceClass="SHiP::SimHit" targetClass="SHiP::SimHit" checksum="[3911017334]" source="std::int32_t geometryNodeId" target="geometry_node_id" code="{ geometry_node_id = onfile.geometryNodeId; }"
// `geometry_node_id` did not exist before v0.4.0 and must read back as 0,
// also in an element reused from an earlier entry (see MCParticle above).
#pragma read sourceClass="SHiP::SimHit" targetClass="SHiP::SimHit" checksum="[3449694654]" source="" target="geometry_node_id" code="{ geometry_node_id = 0; }"
// SimParticle layout eras: v0.1.0-v0.5.0 = 4053157024 (0xf19644a0),
//                          v0.6.0 (snake_case) = 3174449066 (0xbd363faa)
#pragma read sourceClass="SHiP::SimParticle" targetClass="SHiP::SimParticle" checksum="[4053157024]" source="std::int32_t trackId; std::int32_t parentId; std::int32_t pdgCode; std::int32_t creatorProcess" target="track_id,parent_id,pdg_code,creator_process" code="{ track_id = onfile.trackId; parent_id = onfile.parentId; pdg_code = onfile.pdgCode; creator_process = onfile.creatorProcess; }"
// `weight` did not exist in either layout and must read back as 1. This rule
// sets it: ROOT 6.40 takes SimParticle (no user-declared constructor, only
// trivial members) for trivially constructible, ignoring default member
// initializers, and does not construct the elements of a std::vector it reads,
// so a member missing on disk is left 0 unless a rule sets it; reused elements
// would keep their old value, as for MCParticle. A member added to
// SimParticle later needs such a rule for every older checksum.
#pragma read sourceClass="SHiP::SimParticle" targetClass="SHiP::SimParticle" checksum="[4053157024,3174449066]" source="" target="weight" code="{ weight = 1.0; }"

// Digitisation
#pragma link C++ options=version(3) class SHiP::RecHit+;
#pragma link C++ class std::vector<SHiP::RecHit>+;
// RecHit layout eras: v0.3.0-v0.5.0 = 3772464393 (0xe0db3d09)
#pragma read sourceClass="SHiP::RecHit" targetClass="SHiP::RecHit" checksum="[3772464393]" source="std::int32_t detectorId; std::int32_t trackId; std::int32_t pdgCode; double energyDeposit; double pathLength" target="detector_id,track_id,pdg_code,energy_deposit,path_length" code="{ detector_id = onfile.detectorId; track_id = onfile.trackId; pdg_code = onfile.pdgCode; energy_deposit = onfile.energyDeposit; path_length = onfile.pathLength; }"
// The detector wrappers' recHit -> rec_hit rename is mapped through an
// object-typed rule source (SHiP::RecHit recHit). ROOT applies RecHit's own
// rule to the staged member first, so rec_hit gets the renamed fields.
// This works on the RNTuple path with ROOT 6.42; ROOT 6.40 double-freed on
// it, and the TTree path still reads it wrong on 6.42 (see above). Wrapper
// data is on disk in every digitised file from Shannon 0.3 or earlier. The
// rules are scoped to each wrapper's camelCase checksum (v0.3.0-v0.5.0,
// unchanged since the wrappers were added); compat_read_reco_wrappers_v0.5.0
// reads UBTHit through it.
#pragma link C++ options=version(3) class SHiP::UBTHit+;
#pragma link C++ class std::vector<SHiP::UBTHit>+;
#pragma read sourceClass="SHiP::UBTHit" targetClass="SHiP::UBTHit" checksum="[4172140978]" source="SHiP::RecHit recHit" target="rec_hit" code="{ rec_hit = onfile.recHit; }"
#pragma link C++ options=version(3) class SHiP::SBTHit+;
#pragma link C++ class std::vector<SHiP::SBTHit>+;
#pragma read sourceClass="SHiP::SBTHit" targetClass="SHiP::SBTHit" checksum="[569377052]" source="SHiP::RecHit recHit" target="rec_hit" code="{ rec_hit = onfile.recHit; }"
#pragma link C++ options=version(3) class SHiP::TimeDetHit+;
#pragma link C++ class std::vector<SHiP::TimeDetHit>+;
#pragma read sourceClass="SHiP::TimeDetHit" targetClass="SHiP::TimeDetHit" checksum="[3003753307]" source="SHiP::RecHit recHit" target="rec_hit" code="{ rec_hit = onfile.recHit; }"
#pragma link C++ options=version(3) class SHiP::StrawTubesHit+;
#pragma link C++ class std::vector<SHiP::StrawTubesHit>+;
#pragma read sourceClass="SHiP::StrawTubesHit" targetClass="SHiP::StrawTubesHit" checksum="[763285781]" source="SHiP::RecHit recHit" target="rec_hit" code="{ rec_hit = onfile.recHit; }"
// CaloHit layout eras: v0.3.0-v0.5.0 = 4230172364 (0xfc234ecc),
//                      v0.6.0 (rec_hit, version 3) = 131472077 (0x07d61acd).
// Version 4 adds channel, n_photoelectrons and adc. RNTuple reads a member
// that is missing on disk as zero, not as its default member initialiser
// (seen with ROOT 6.42 for std::vector<SHiP::CaloHit>), which would turn the
// unset channel -1 into channel 0, a real channel. The rules for both older
// layouts therefore set the added members to the defaults of a fresh
// CaloHit; compat_read_calo_v0.6.0 fails without it.
#pragma link C++ options=version(4) class SHiP::CaloHit+;
#pragma link C++ class std::vector<SHiP::CaloHit>+;
#pragma read sourceClass="SHiP::CaloHit" targetClass="SHiP::CaloHit" checksum="[4230172364]" source="SHiP::RecHit recHit" target="rec_hit,channel,n_photoelectrons,adc" code="{ rec_hit = onfile.recHit; SHiP::CaloHit const defaults; channel = defaults.channel; n_photoelectrons = defaults.n_photoelectrons; adc = defaults.adc; }"
#pragma read sourceClass="SHiP::CaloHit" targetClass="SHiP::CaloHit" checksum="[131472077]" source="" target="channel,n_photoelectrons,adc" code="{ SHiP::CaloHit const defaults; channel = defaults.channel; n_photoelectrons = defaults.n_photoelectrons; adc = defaults.adc; }"

// Reconstruction
#pragma link C++ options=version(4) class SHiP::TrackFitResult+;
#pragma link C++ class std::vector<SHiP::TrackFitResult>+;
// TrackFitResult layout eras: v0.3.0-v0.5.0 = 3517659236 (0xd1ab3864),
// v0.6.0 = 1887918551 (0x708759d7, version 3). Before v0.7.0 `time` was the
// time of the earliest unfitted state, wherever that was; since v0.7.0 it is
// the smoothed time at the reference surface. Old values must not pass for
// new ones, so both rules below reset `time` instead of reading it. The `*_t`
// vectors added in v0.7.0 read back empty.
#pragma read sourceClass="SHiP::TrackFitResult" targetClass="SHiP::TrackFitResult" checksum="[1887918551]" source="" target="time" code="{ time = 0; }"
#pragma read sourceClass="SHiP::TrackFitResult" targetClass="SHiP::TrackFitResult" checksum="[3517659236]" source="std::int32_t nMeas; std::int32_t fitStatus; double qoverp; std::array<double,3> refLoc; std::vector<double> inputMeasurementsX; std::vector<double> inputMeasurementsY; std::vector<double> fittedMeasurementsX; std::vector<double> fittedMeasurementsY; std::vector<double> residualsX; std::vector<double> residualsY" target="n_meas,fit_status,q_over_p,time,ref_loc,input_measurements_x,input_measurements_y,fitted_measurements_x,fitted_measurements_y,residuals_x,residuals_y" code="{ n_meas = onfile.nMeas; fit_status = onfile.fitStatus; q_over_p = onfile.qoverp; time = 0; ref_loc = onfile.refLoc; input_measurements_x = onfile.inputMeasurementsX; input_measurements_y = onfile.inputMeasurementsY; fitted_measurements_x = onfile.fittedMeasurementsX; fitted_measurements_y = onfile.fittedMeasurementsY; residuals_x = onfile.residualsX; residuals_y = onfile.residualsY; }"
#pragma link C++ options=version(3) class SHiP::RecParticle+;
#pragma link C++ class std::vector<SHiP::RecParticle>+;
// RecParticle layout eras: v0.1.0-v0.2.0 = 2059331417 (0x7abee759),
//                          v0.3.0-v0.5.0 (adds hits) = 3910067879 (0xe90ee6a7)
#pragma read sourceClass="SHiP::RecParticle" targetClass="SHiP::RecParticle" checksum="[2059331417,3910067879]" source="std::int32_t trackId; std::int32_t parentId; std::int32_t pdgCode; std::int32_t creatorProcess; double ipPV" target="track_id,parent_id,pdg_code,creator_process,ip_pv" code="{ track_id = onfile.trackId; parent_id = onfile.parentId; pdg_code = onfile.pdgCode; creator_process = onfile.creatorProcess; ip_pv = onfile.ipPV; }"
// `hits` did not exist before v0.3.0 and must read back empty, also in an
// element reused from an earlier entry (see MCParticle above).
#pragma read sourceClass="SHiP::RecParticle" targetClass="SHiP::RecParticle" checksum="[2059331417]" source="" target="hits" code="{ hits.clear(); }"
#endif
