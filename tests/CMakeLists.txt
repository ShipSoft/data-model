find_package(ROOT REQUIRED COMPONENTS Core RIO ROOTNTuple)

# The data classes are header-only, so the test executables reference no
# symbols from libSHiPDataModel. Disable --as-needed for it to keep the
# DT_NEEDED entry that loads the ROOT dictionary at startup.
# Apple's linker has no --as-needed; its counterpart is -dead_strip_dylibs (in
# conda-forge's LDFLAGS), which spares libraries linked with -needed_library.
# CMake's NEEDED_LIBRARY feature passes that, but only exists on Apple.
if(APPLE)
    set(link_dictionary "$<LINK_LIBRARY:NEEDED_LIBRARY,SHiPDataModel>")
else()
    set(link_dictionary -Wl,--no-as-needed SHiPDataModel -Wl,--as-needed)
endif()

add_executable(test_rntuple_io test_rntuple_io.cpp)
target_link_libraries(
    test_rntuple_io
    PRIVATE ${link_dictionary} ROOT::Core ROOT::RIO ROOT::ROOTNTuple
)
add_test(NAME rntuple_io COMMAND test_rntuple_io)

# Provenance records: write next to a parallel-written event RNTuple, read
# back, merge as hadd does, and refuse mismatched schemas.
add_executable(test_provenance test_provenance.cpp)
target_link_libraries(
    test_provenance
    PRIVATE SHiP::DataModelIO ROOT::Core ROOT::RIO ROOT::ROOTNTuple
)
add_test(NAME provenance COMMAND test_provenance)

# Units and quantity views are headers-only: no dictionary, no ROOT.
add_executable(test_units test_units.cpp)
target_link_libraries(test_units PRIVATE SHiP::Units)
add_test(NAME units COMMAND test_units)

# The mother-index invariants are pure header logic: no dictionary, no ROOT.
# SHiP::Units is linked for the include/ search path it carries.
add_executable(test_mc_mothers test_mc_mothers.cpp)
target_link_libraries(test_mc_mothers PRIVATE SHiP::Units)
add_test(NAME mc_mothers COMMAND test_mc_mothers)

# Every public header, compiled once on its own. There is no test to run: the
# build either succeeds or the header does not stand alone. It also puts the
# headers no other test includes into compile_commands.json, which is the only
# way clang-tidy reaches them - see the comment in headers_compile.cpp.
add_library(headers_compile OBJECT headers_compile.cpp)
target_link_libraries(
    headers_compile
    PRIVATE SHiPDataModel SHiP::DataModelIO SHiP::Units
)

# --- Backward-compatibility suite (see data/README.md) ---

add_executable(write_reference write_reference.cpp)
target_link_libraries(
    write_reference
    PRIVATE ${link_dictionary} ROOT::Core ROOT::RIO ROOT::ROOTNTuple
)

add_executable(test_read_reference test_read_reference.cpp)
target_link_libraries(
    test_read_reference
    PRIVATE ${link_dictionary} ROOT::Core ROOT::RIO ROOT::ROOTNTuple
)

# One ctest test per committed reference file, for clear failure attribution.
# CONFIGURE_DEPENDS: a file added at release time is picked up on reconfigure.
file(
    GLOB reference_files
    CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/data/reference_*.root"
)
foreach(ref IN LISTS reference_files)
    if(ref MATCHES "reference_(v[0-9]+\\.[0-9]+\\.[0-9]+|head)\\.root$")
        set(label ${CMAKE_MATCH_1})
        add_test(
            NAME compat_read_${label}
            COMMAND test_read_reference ${ref} ${label}
        )
    endif()
endforeach()

# The reconstruction fixtures: TrackFitResult and a detector wrapper, which the
# reference files above do not carry. One test per RNTuple per fixture.
add_executable(write_reco_fixture write_reco_fixture.cpp)
target_link_libraries(
    write_reco_fixture
    PRIVATE ${link_dictionary} ROOT::Core ROOT::RIO ROOT::ROOTNTuple
)

add_executable(test_read_reco_fixture test_read_reco_fixture.cpp)
target_link_libraries(
    test_read_reco_fixture
    PRIVATE ${link_dictionary} ROOT::Core ROOT::RIO ROOT::ROOTNTuple
)

# Like the reference files, the fixtures are found by glob, so the ones
# scripts/release.sh adds are picked up on reconfigure.
file(
    GLOB reco_fixtures
    CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/data/reco_fixture_v*.root"
)
foreach(reco_fixture IN LISTS reco_fixtures)
    if(reco_fixture MATCHES "reco_fixture_(v[0-9]+\\.[0-9]+\\.[0-9]+)\\.root$")
        set(version ${CMAKE_MATCH_1})
        foreach(ntuple IN ITEMS trackfits wrappers)
            add_test(
                NAME compat_read_reco_${ntuple}_${version}
                COMMAND
                    test_read_reco_fixture ${reco_fixture} ${ntuple} ${version}
            )
        endforeach()
    endif()
endforeach()
# The v0.5.0 wrappers test reads UBTHit through the recHit -> rec_hit rule and
# compares every rec_hit member, so a read that returns default rec_hits fails
# here. v0.6.0 already writes rec_hit and needs no rule.

# Round trip of the current layout: write the recipe with this build, then
# read it back with nothing masked, so members added since v0.5.0 (e.g. the
# TrackFitResult time vectors) are checked with values, not only as empty.
set(reco_current ${CMAKE_CURRENT_BINARY_DIR}/reco_current.root)
add_test(NAME write_reco_current COMMAND write_reco_fixture ${reco_current})
set_tests_properties(write_reco_current PROPERTIES FIXTURES_SETUP reco_current)
foreach(ntuple IN ITEMS trackfits wrappers)
    add_test(
        NAME roundtrip_reco_${ntuple}
        COMMAND test_read_reco_fixture ${reco_current} ${ntuple} current
    )
    set_tests_properties(
        roundtrip_reco_${ntuple}
        PROPERTIES FIXTURES_REQUIRED reco_current
    )
endforeach()
# The CaloHit fixtures, from v0.6.0 (before CaloHit gained its own members)
# on. Kept apart from the reconstruction fixtures (see data/README.md).
add_executable(write_calo_fixture write_calo_fixture.cpp)
target_link_libraries(
    write_calo_fixture
    PRIVATE ${link_dictionary} ROOT::Core ROOT::RIO ROOT::ROOTNTuple
)
file(
    GLOB calo_fixtures
    CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/data/calo_fixture_v*.root"
)
foreach(calo_fixture IN LISTS calo_fixtures)
    if(calo_fixture MATCHES "calo_fixture_(v[0-9]+\\.[0-9]+\\.[0-9]+)\\.root$")
        set(version ${CMAKE_MATCH_1})
        add_test(
            NAME compat_read_calo_${version}
            COMMAND test_read_reco_fixture ${calo_fixture} calo ${version}
        )
    endif()
endforeach()

# The snapshot tool needs the list of dictionary classes; derive it from
# LinkDef.h so newly linked classes enter the snapshot automatically.
#
# Both regexes match on pragma structure rather than on the namespace, so a
# namespace rename does not need a matching edit here. Selecting the lines and
# extracting the name are separate steps on purpose: a `pragma link` line that
# the extraction cannot parse is a hard error rather than an empty entry, so a
# future change to how classes are spelled in LinkDef.h surfaces here instead
# of as a puzzling dictionary miss further down.
#
# The long-term fix is to stop parsing LinkDef.h from CMake at all and
# enumerate the dictionary at runtime from gROOT->GetListOfClasses(), filtered
# by declaring library.
file(
    STRINGS ${PROJECT_SOURCE_DIR}/include/SHiP/LinkDef.h
    linkdef_lines
    REGEX "^ *#pragma link C\\+\\+ .*class "
)
set(dictionary_classes "")
set(dictionary_class_count 0)
foreach(line IN LISTS linkdef_lines)
    if(NOT line MATCHES "class +([^-!+;]+)[-!+]*;")
        message(
            FATAL_ERROR
            "cannot extract a class name from this LinkDef.h line: ${line}"
        )
    endif()
    string(STRIP "${CMAKE_MATCH_1}" cls)
    # Template instantiations are dictionary entries, but the snapshot
    # enumerates the classes themselves, which it reaches as members.
    if(cls MATCHES "<")
        continue()
    endif()
    string(APPEND dictionary_classes "\"${cls}\",\n")
    math(EXPR dictionary_class_count "${dictionary_class_count} + 1")
endforeach()
if(dictionary_class_count EQUAL 0)
    message(
        FATAL_ERROR
        "no classes parsed from include/SHiP/LinkDef.h; the parser above and "
        "LinkDef.h have drifted apart"
    )
endif()
file(
    CONFIGURE
    OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/dictionary_classes.inc
    CONTENT "${dictionary_classes}"
    @ONLY
)

add_executable(schema_snapshot schema_snapshot.cpp)
target_include_directories(schema_snapshot PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
target_link_libraries(
    schema_snapshot
    PRIVATE ${link_dictionary} ROOT::Core ROOT::RIO ROOT::ROOTNTuple
)
add_test(
    NAME schema_snapshot
    COMMAND
        schema_snapshot --check
        ${CMAKE_CURRENT_SOURCE_DIR}/data/schema_snapshot.txt
)
