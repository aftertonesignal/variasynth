#include "engine/factory_defaults.hpp"
#include "factory_library_content.hpp"
#include "patch_library.hpp"
#include "program_editor_model.hpp"

#include <juce_core/juce_core.h>

#include <cstdlib>
#include <iostream>
#include <set>
#include <string>
#include <vector>

namespace
{

namespace controller = variasynth::controller;
namespace protocol = variasynth::protocol;

void Expect(bool condition, const char* message)
{
    if(condition)
        return;
    std::cerr << "FAIL: " << message << '\n';
    std::exit(1);
}

protocol::PerformanceState MakeFactoryPerformance()
{
    protocol::PerformanceState performance;
    for(uint8_t part = 0U; part < 4U; ++part)
        performance.programs[part]
            = variasynth::MakeFactoryDefaultProgram(part);
    return performance;
}

void ExpectFactoryArtifactRoundTrip(const controller::LibraryEntry& entry)
{
    std::vector<uint8_t> bytes;
    controller::LibraryArtifact decoded;
    Expect(controller::EncodeLibraryArtifact(entry.artifact, &bytes),
           "every Factory item must encode as a portable library artifact");
    Expect(controller::DecodeLibraryArtifact(
               bytes.data(), bytes.size(), &decoded)
               == controller::LibraryArtifactDecodeStatus::Ok,
           "every encoded Factory item must decode exactly");
    Expect(decoded.kind == entry.artifact.kind
               && decoded.identifier == entry.artifact.identifier
               && decoded.name == entry.artifact.name
               && decoded.author == entry.artifact.author,
           "Factory artifact metadata must round-trip exactly");
    if(entry.artifact.kind == controller::LibraryArtifactKind::Patch)
    {
        Expect(controller::SameEditorProgram(
                   decoded.program, entry.artifact.program),
               "Factory Patch Program must round-trip exactly");
    }
    else
    {
        Expect(controller::SameEditorPerformance(
                   decoded.performance, entry.artifact.performance),
               "Factory Performance must round-trip exactly");
    }
}

void TestFactoryContrastContract()
{
    const auto rainplate = variasynth::MakeRainplateFactoryProgram();
    const auto clay_knock = controller::MakeClayKnockFactoryProgram();
    Expect(clay_knock.modaline.parameters.decay_seconds
                   < 0.5f * rainplate.modaline.parameters.decay_seconds
               && clay_knock.modaline.parameters.contact_seconds
                      >= 4.0f
                             * rainplate.modaline.parameters.contact_seconds,
           "Clay Knock must remain a short broad-contact contrast to Rainplate");

    const auto tautwire = variasynth::MakeTautwireFactoryProgram();
    const auto low_loom = controller::MakeLowLoomFactoryProgram();
    Expect(low_loom.stringline.parameters.decay_seconds
                   >= 2.0f * tautwire.stringline.parameters.decay_seconds
               && low_loom.stringline.parameters.hardness
                      <= 0.5f * tautwire.stringline.parameters.hardness
               && low_loom.stringline.parameters.noise_mix
                      <= 0.5f * tautwire.stringline.parameters.noise_mix,
           "Low Loom must remain a long soft low-noise contrast to Tautwire");

    const auto prism_knock = variasynth::MakePrismKnockFactoryProgram();
    const auto arc_bloom = controller::MakeArcBloomFactoryProgram();
    Expect(arc_bloom.phasine.parameters.decay_seconds
                   >= 2.0f * prism_knock.phasine.parameters.decay_seconds
               && arc_bloom.phasine.parameters.distortion
                      < prism_knock.phasine.parameters.distortion
               && arc_bloom.phasine.parameters.resonance
                      > prism_knock.phasine.parameters.resonance,
           "Arc Bloom must remain a slower smoother resonant contrast to Prism Knock");

    const auto frostbow = variasynth::MakeFrostbowFactoryProgram();
    const auto rosin_current = controller::MakeRosinCurrentFactoryProgram();
    Expect(rosin_current.glassine.parameters.decay_seconds
                   >= 2.0f * frostbow.glassine.parameters.decay_seconds
               && rosin_current.glassine.parameters.speed
                      < frostbow.glassine.parameters.speed
               && rosin_current.glassine.parameters.pressure
                      > frostbow.glassine.parameters.pressure,
           "Rosin Current must remain a slower high-pressure contrast to Frostbow");

    Expect(protocol::IsValidPerformanceState(
               controller::MakeCounterformFactoryPerformance()),
           "alternate Factory Performance must satisfy the canonical state contract");
}

void TestFactoryAndLazyUserStore()
{
    const auto root = juce::File("/private/tmp")
                          .getNonexistentChildFile(
                              "variasynth-patch-library-test", {}, true);
    controller::PatchLibrary library(root);
    Expect(!root.exists(),
           "ordinary library construction must not create user storage");
    const auto factory_patches
        = library.Find(controller::LibraryCollection::Factory,
                       controller::LibraryArtifactKind::Patch);
    const auto factory_performances
        = library.Find(controller::LibraryCollection::Factory,
                       controller::LibraryArtifactKind::Performance);
    Expect(factory_patches.size() == 8U
               && factory_performances.size() == 2U,
           "factory library must expose eight Patches and two Performances");

    const variasynth::StructureId machines[] = {
        variasynth::StructureId::Modaline,
        variasynth::StructureId::Stringline,
        variasynth::StructureId::Phasine,
        variasynth::StructureId::Glassine,
    };
    for(const auto machine : machines)
    {
        Expect(library.Find(controller::LibraryCollection::Factory,
                            controller::LibraryArtifactKind::Patch,
                            machine)
                       .size()
                   == 2U,
               "each Machine must expose two contrasting Factory Patches");
    }

    const auto* tautwire
        = library.FindByIdentifier("factory.stringline.tautwire");
    const auto* low_loom
        = library.FindByIdentifier("factory.stringline.low-loom");
    Expect(tautwire != nullptr && low_loom != nullptr
               && tautwire->artifact.name == "Tautwire"
               && low_loom->artifact.name == "Low Loom",
           "Machine filtering must retain both Stringline Factory Patches");

    const auto* counterform
        = library.FindByIdentifier("factory.performance.counterform");
    Expect(counterform != nullptr
               && counterform->artifact.kind
                      == controller::LibraryArtifactKind::Performance
               && controller::SameEditorPerformance(
                   counterform->artifact.performance,
                   controller::MakeCounterformFactoryPerformance()),
           "Counterform must carry all four alternate Factory Patches");
    for(uint8_t part = 0U; part < 4U; ++part)
    {
        Expect(counterform->artifact.performance.midi_channels[part]
                   == part,
               "alternate Factory Performance must preserve MIDI channels 1 through 4");
    }

    std::set<std::string> identifiers;
    std::set<std::string> names;
    for(const auto* entry : factory_patches)
    {
        Expect(identifiers.insert(entry->artifact.identifier).second
                   && names.insert(entry->artifact.name).second,
               "Factory Patch names and identifiers must be unique");
        ExpectFactoryArtifactRoundTrip(*entry);
    }
    for(const auto* entry : factory_performances)
    {
        Expect(identifiers.insert(entry->artifact.identifier).second
                   && names.insert(entry->artifact.name).second,
               "Factory Performance names and identifiers must be unique");
        ExpectFactoryArtifactRoundTrip(*entry);
    }

    const auto patch = library.SaveUserPatch(
        "My Taut Wire", variasynth::MakeTautwireFactoryProgram(), "Owner");
    Expect(patch.status == controller::LibraryStoreStatus::Ok
               && !patch.identifier.empty() && root.isDirectory(),
           "first user Patch save must create the store and verify the file");
    const auto performance = library.SaveUserPerformance(
        "My Four Parts", MakeFactoryPerformance());
    Expect(performance.status == controller::LibraryStoreStatus::Ok,
           "complete user Performance must save atomically");

    controller::PatchLibrary reloaded(root);
    const auto user_patches
        = reloaded.Find(controller::LibraryCollection::User,
                        controller::LibraryArtifactKind::Patch);
    const auto user_performances
        = reloaded.Find(controller::LibraryCollection::User,
                        controller::LibraryArtifactKind::Performance);
    Expect(user_patches.size() == 1U
               && user_patches.front()->artifact.name == "My Taut Wire"
               && user_performances.size() == 1U
               && user_performances.front()->artifact.name
                      == "My Four Parts"
               && reloaded.RejectedUserFileCount() == 0U,
           "new library instance must reload exact saved artifacts");

    auto changed_patch = variasynth::MakeTautwireFactoryProgram();
    changed_patch.stringline.parameters.level = 0.31f;
    const auto overwritten_patch = reloaded.OverwriteUserPatch(
        patch.identifier, changed_patch);
    const auto* reloaded_patch
        = reloaded.FindByIdentifier(patch.identifier);
    Expect(overwritten_patch.status
                   == controller::LibraryStoreStatus::Ok
               && overwritten_patch.identifier == patch.identifier
               && reloaded_patch != nullptr
               && reloaded_patch->artifact.name == "My Taut Wire"
               && reloaded_patch->artifact.author == "Owner"
               && controller::SameEditorProgram(
                   reloaded_patch->artifact.program, changed_patch),
           "User Patch overwrite must preserve identity and metadata while replacing content");

    auto changed_performance = MakeFactoryPerformance();
    changed_performance.programs[0].modaline.parameters.aspect = 1.7f;
    const auto overwritten_performance
        = reloaded.OverwriteUserPerformance(
            performance.identifier, changed_performance);
    const auto* reloaded_performance
        = reloaded.FindByIdentifier(performance.identifier);
    Expect(overwritten_performance.status
                   == controller::LibraryStoreStatus::Ok
               && overwritten_performance.identifier
                      == performance.identifier
               && reloaded_performance != nullptr
               && reloaded_performance->artifact.name
                      == "My Four Parts"
               && controller::SameEditorPerformance(
                   reloaded_performance->artifact.performance,
                   changed_performance),
           "User Performance overwrite must preserve identity while replacing all four Parts");

    const auto* factory_patch
        = reloaded.FindByIdentifier("factory.stringline.tautwire");
    Expect(factory_patch != nullptr,
           "factory overwrite guard fixture must exist");
    const auto factory_before = factory_patch->artifact.program;
    const auto rejected_overwrite = reloaded.OverwriteUserPatch(
        factory_patch->artifact.identifier, changed_patch);
    factory_patch
        = reloaded.FindByIdentifier("factory.stringline.tautwire");
    Expect(rejected_overwrite.status
                   == controller::LibraryStoreStatus::NotWritable
               && factory_patch != nullptr
               && controller::SameEditorProgram(
                   factory_patch->artifact.program, factory_before),
           "Factory Patch overwrite must fail closed without changing content");

    const auto duplicate
        = root.getChildFile("duplicate.vspatch");
    const auto overwritten_user_patches
        = reloaded.Find(controller::LibraryCollection::User,
                        controller::LibraryArtifactKind::Patch);
    Expect(overwritten_user_patches.front()->source_file.copyFileTo(
               duplicate),
           "duplicate-ID fixture must copy one valid Patch container");
    reloaded.ReloadUser();
    Expect(reloaded.RejectedUserFileCount() == 2U
               && reloaded.Find(controller::LibraryCollection::User,
                                controller::LibraryArtifactKind::Patch)
                          .empty(),
           "both files in a duplicate-ID set must fail closed");
    Expect(duplicate.deleteFile(),
           "duplicate-ID fixture must remove its isolated copy");
    reloaded.ReloadUser();

    const uint8_t broken[] = {0x56U, 0x53U, 0x4cU, 0x31U};
    Expect(root.getChildFile("broken.vspatch")
               .replaceWithData(broken, sizeof(broken)),
           "rejection fixture must write one malformed candidate");
    reloaded.ReloadUser();
    Expect(reloaded.RejectedUserFileCount() == 1U
               && reloaded.Find(controller::LibraryCollection::User,
                                controller::LibraryArtifactKind::Patch)
                          .size()
                      == 1U,
           "malformed user artifact must fail closed without hiding valid files");

    reloaded.SetProjectPerformance(
        "Current Project", MakeFactoryPerformance());
    Expect(reloaded.Find(controller::LibraryCollection::Project,
                         controller::LibraryArtifactKind::Performance)
                   .size()
               == 1U,
           "project collection must accept one validated in-memory snapshot");

    Expect(root.deleteRecursively(),
           "library test must remove its isolated temporary store");
}

void TestInvalidSaveDoesNotCreateStorage()
{
    const auto root = juce::File("/private/tmp")
                          .getNonexistentChildFile(
                              "variasynth-invalid-library-test", {}, true);
    controller::PatchLibrary library(root);
    auto invalid = variasynth::MakeRainplateFactoryProgram();
    invalid.structure_id = variasynth::StructureId::Invalid;
    const auto result = library.SaveUserPatch("Broken", invalid);
    Expect(result.status == controller::LibraryStoreStatus::InvalidArtifact
               && !root.exists(),
           "invalid musical state must fail before creating user storage");
}

std::size_t CountFiles(const juce::File& directory)
{
    return static_cast<std::size_t>(
        directory.getNumberOfChildFiles(juce::File::findFiles, "*"));
}

void TestOverwriteFollowsRenamedFile()
{
    const auto root = juce::File("/private/tmp")
                          .getNonexistentChildFile(
                              "variasynth-renamed-library-test", {}, true);
    controller::PatchLibrary library(root);
    const auto saved = library.SaveUserPatch(
        "Bell", variasynth::MakeRainplateFactoryProgram());
    Expect(saved.status == controller::LibraryStoreStatus::Ok
               && CountFiles(root) == 1U,
           "a save must leave exactly its one file behind");

    // The user gives the file a readable name in the Finder.
    const auto* entry = library.FindByIdentifier(saved.identifier);
    Expect(entry != nullptr, "renamed-file fixture must be listed");
    const auto renamed = root.getChildFile("My Favourite Bell.vspatch");
    Expect(entry->source_file.moveFileTo(renamed),
           "renamed-file fixture must move the saved Patch");
    library.ReloadUser();

    auto changed = variasynth::MakeRainplateFactoryProgram();
    changed.modaline.parameters.contact_position = 0.31f;
    const auto overwritten
        = library.OverwriteUserPatch(saved.identifier, changed);
    entry = library.FindByIdentifier(saved.identifier);
    Expect(overwritten.status == controller::LibraryStoreStatus::Ok
               && overwritten.identifier == saved.identifier
               && library.RejectedUserFileCount() == 0U
               && CountFiles(root) == 1U
               && entry != nullptr
               && entry->source_file == renamed
               && controller::SameEditorProgram(
                   entry->artifact.program, changed),
           "overwriting a renamed file must update it in place, not add a "
           "second copy that hides both");

    Expect(root.deleteRecursively(),
           "renamed-file test must remove its isolated store");
}

void TestUserFolderCannotImpersonateFactory()
{
    const auto root = juce::File("/private/tmp")
                          .getNonexistentChildFile(
                              "variasynth-impersonation-test", {}, true);
    Expect(root.createDirectory(),
           "impersonation fixture must create its store");
    controller::LibraryArtifact impostor;
    impostor.kind = controller::LibraryArtifactKind::Patch;
    impostor.identifier = "factory.modaline.rainplate";
    impostor.name = "Rainplate";
    impostor.program = controller::MakeClayKnockFactoryProgram();
    std::vector<uint8_t> bytes;
    Expect(controller::EncodeLibraryArtifact(impostor, &bytes)
               && root.getChildFile("rainplate.vspatch")
                      .replaceWithData(bytes.data(), bytes.size()),
           "impersonation fixture must write a well-formed container");

    controller::PatchLibrary library(root);
    const auto* rainplate
        = library.FindByIdentifier("factory.modaline.rainplate");
    Expect(library.RejectedUserFileCount() == 1U
               && library.Find(controller::LibraryCollection::User,
                               controller::LibraryArtifactKind::Patch)
                      .empty()
               && rainplate != nullptr
               && rainplate->collection
                      == controller::LibraryCollection::Factory
               && controller::SameEditorProgram(
                   rainplate->artifact.program,
                   variasynth::MakeRainplateFactoryProgram()),
           "a user file must not be listed under a factory identifier");

    Expect(root.deleteRecursively(),
           "impersonation test must remove its isolated store");
}

void TestStrayFilesDoNotHideOrStall()
{
    const auto root = juce::File("/private/tmp")
                          .getNonexistentChildFile(
                              "variasynth-stray-library-test", {}, true);
    controller::PatchLibrary library(root);
    const auto saved = library.SaveUserPatch(
        "Bell", variasynth::MakeRainplateFactoryProgram());
    Expect(saved.status == controller::LibraryStoreStatus::Ok,
           "stray-file fixture must save one Patch");
    const auto* entry = library.FindByIdentifier(saved.identifier);
    Expect(entry != nullptr, "stray-file fixture must be listed");

    // A complete temporary left by a save that never finished carries the
    // same identifier as the file it was about to replace.
    Expect(entry->source_file.copyFileTo(
               root.getChildFile(".interrupted-save.vstmp")),
           "stray-file fixture must leave one interrupted temporary");
    library.ReloadUser();
    Expect(library.RejectedUserFileCount() == 0U
               && library.FindByIdentifier(saved.identifier) != nullptr,
           "an interrupted save must not hide the sound it was replacing");

#if JUCE_MAC || JUCE_LINUX
    // A FIFO with a library extension has no end and blocks its opener.
    const auto pipe = root.getChildFile("endless.vspatch");
    Expect(std::system(("mkfifo '" + pipe.getFullPathName().toStdString()
                        + "'")
                           .c_str())
               == 0,
           "stray-file fixture must create a FIFO");
    library.ReloadUser();
    Expect(library.RejectedUserFileCount() == 1U
               && library.FindByIdentifier(saved.identifier) != nullptr,
           "a non-regular file must be refused without being opened");
#endif

    Expect(root.deleteRecursively(),
           "stray-file test must remove its isolated store");
}

void TestDeceptiveNamesAreRefused()
{
    const auto root = juce::File("/private/tmp")
                          .getNonexistentChildFile(
                              "variasynth-deceptive-name-test", {}, true);
    controller::PatchLibrary library(root);
    const auto program = variasynth::MakeRainplateFactoryProgram();
    // U+202E RIGHT-TO-LEFT OVERRIDE, U+0085 NEXT LINE, U+2066 isolate.
    const std::string deceptive[] = {
        std::string("Bell\xe2\x80\xae") + "llaB",
        std::string("Bell\xc2\x85"),
        std::string("\xe2\x81\xa6") + "Bell",
    };
    for(const auto& name : deceptive)
    {
        Expect(library.SaveUserPatch(name, program).status
                   == controller::LibraryStoreStatus::InvalidArtifact,
               "a name carrying display controls must be refused");
    }
    // Ordinary non-ASCII names stay welcome, as does a name of exactly the
    // stored limit; one byte more is refused instead of silently dropped.
    Expect(library.SaveUserPatch(std::string("Gl\xc3\xb6") + "ckchen \xe9\x90\x98",
                                 program)
                   .status
               == controller::LibraryStoreStatus::Ok,
           "ordinary non-ASCII names must be accepted");
    Expect(library.SaveUserPatch(
                      std::string(controller::kMaximumLibraryNameBytes, 'a'),
                      program)
                       .status
                   == controller::LibraryStoreStatus::Ok
               && library.SaveUserPatch(
                             std::string(
                                 controller::kMaximumLibraryNameBytes + 1U,
                                 'a'),
                             program)
                          .status
                      == controller::LibraryStoreStatus::InvalidArtifact,
           "the name limit must be exact and reported");

    Expect(root.deleteRecursively(),
           "deceptive-name test must remove its isolated store");
}

} // namespace

int main()
{
    TestFactoryContrastContract();
    TestFactoryAndLazyUserStore();
    TestInvalidSaveDoesNotCreateStorage();
    TestOverwriteFollowsRenamedFile();
    TestUserFolderCannotImpersonateFactory();
    TestStrayFilesDoNotHideOrStall();
    TestDeceptiveNamesAreRefused();
    std::cout << "variasynth_patch_library_tests: pass\n";
    return 0;
}
