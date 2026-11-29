#include "patch_library.hpp"

#include "factory_library_content.hpp"

#include <algorithm>
#include <filesystem>
#include <memory>
#include <set>
#include <system_error>

namespace variasynth
{
namespace controller
{
namespace
{

constexpr const char* kPatchExtension = ".vspatch";
constexpr const char* kPerformanceExtension = ".vsperformance";
// An in-progress save. It is deliberately not a library extension: a complete
// temporary left behind by a crash carries the same identifier as the file it
// was about to replace, and two files with one identifier hide each other.
constexpr const char* kTemporaryExtension = ".vstmp";
constexpr const char* kUserIdentifierPrefix = "user.";

LibraryEntry MakeFactoryPatch(const char* identifier,
                              const char* name,
                              const Program& program)
{
    LibraryEntry entry;
    entry.collection = LibraryCollection::Factory;
    entry.artifact.kind = LibraryArtifactKind::Patch;
    entry.artifact.identifier = identifier;
    entry.artifact.name = name;
    entry.artifact.author = "Variasynth";
    entry.artifact.program = program;
    entry.read_only = true;
    return entry;
}

juce::String ExtensionFor(LibraryArtifactKind kind)
{
    return kind == LibraryArtifactKind::Patch
               ? juce::String(kPatchExtension)
               : juce::String(kPerformanceExtension);
}

bool IsLibraryExtension(const juce::File& file)
{
    const auto extension = file.getFileExtension();
    return extension.equalsIgnoreCase(kPatchExtension)
           || extension.equalsIgnoreCase(kPerformanceExtension);
}

std::string NewUserIdentifier()
{
    return kUserIdentifierPrefix + juce::Uuid().toString().toStdString();
}

bool IsUserIdentifier(const std::string& identifier)
{
    return identifier.rfind(kUserIdentifierPrefix, 0U) == 0U;
}

/**
 * Reads a whole library file, or nothing.
 *
 * Only a regular file is opened: a FIFO or device that happens to carry a
 * library extension would block the open or never end. The read itself is
 * bounded as well, because the size checked beforehand can change underneath.
 */
bool ReadLibraryFile(const juce::File& file, std::vector<uint8_t>* bytes)
{
    std::error_code error;
    const std::filesystem::path path(
        file.getFullPathName().toWideCharPointer());
    if(!std::filesystem::is_regular_file(path, error) || error)
        return false;

    juce::FileInputStream input(file);
    if(!input.openedOk())
        return false;
    std::vector<uint8_t> buffer(kMaximumLibraryArtifactBytes + 1U);
    std::size_t total = 0U;
    while(total < buffer.size())
    {
        const int count = input.read(
            buffer.data() + total,
            static_cast<int>(buffer.size() - total));
        if(count < 0)
            return false;
        if(count == 0)
            break;
        total += static_cast<std::size_t>(count);
    }
    if(total == 0U || total > kMaximumLibraryArtifactBytes)
        return false;
    buffer.resize(total);
    *bytes = std::move(buffer);
    return true;
}

} // namespace

PatchLibrary::PatchLibrary(juce::File user_directory)
    : user_directory_(std::move(user_directory)),
      factory_entries_(MakeFactoryEntries())
{
    ReloadUser();
}

juce::File PatchLibrary::DefaultUserDirectory()
{
    return juce::File::getSpecialLocation(
               juce::File::userApplicationDataDirectory)
        .getChildFile("Aftertone & Signal")
        .getChildFile("Variasynth")
        .getChildFile("Library");
}

std::vector<LibraryEntry> PatchLibrary::MakeFactoryEntries()
{
    std::vector<LibraryEntry> entries;
    entries.push_back(MakeFactoryPatch("factory.modaline.rainplate",
                                       "Rainplate",
                                       MakeRainplateFactoryProgram()));
    entries.push_back(MakeFactoryPatch("factory.modaline.clay-knock",
                                       "Clay Knock",
                                       MakeClayKnockFactoryProgram()));
    entries.push_back(MakeFactoryPatch("factory.stringline.tautwire",
                                       "Tautwire",
                                       MakeTautwireFactoryProgram()));
    entries.push_back(MakeFactoryPatch("factory.stringline.low-loom",
                                       "Low Loom",
                                       MakeLowLoomFactoryProgram()));
    entries.push_back(MakeFactoryPatch("factory.phasine.prism-knock",
                                       "Prism Knock",
                                       MakePrismKnockFactoryProgram()));
    entries.push_back(MakeFactoryPatch("factory.phasine.arc-bloom",
                                       "Arc Bloom",
                                       MakeArcBloomFactoryProgram()));
    entries.push_back(MakeFactoryPatch("factory.glassine.frostbow",
                                       "Frostbow",
                                       MakeFrostbowFactoryProgram()));
    entries.push_back(MakeFactoryPatch("factory.glassine.rosin-current",
                                       "Rosin Current",
                                       MakeRosinCurrentFactoryProgram()));

    LibraryEntry performance;
    performance.collection = LibraryCollection::Factory;
    performance.artifact.kind = LibraryArtifactKind::Performance;
    performance.artifact.identifier = "factory.performance.default";
    performance.artifact.name = "Factory Performance";
    performance.artifact.author = "Variasynth";
    performance.artifact.performance = MakeFactoryPerformance();
    performance.read_only = true;
    entries.push_back(performance);

    performance.artifact.identifier = "factory.performance.counterform";
    performance.artifact.name = "Counterform";
    performance.artifact.performance = MakeCounterformFactoryPerformance();
    entries.push_back(performance);
    return entries;
}

bool PatchLibrary::EntryLess(const LibraryEntry& first,
                             const LibraryEntry& second)
{
    const int by_name = juce::String::fromUTF8(
                            first.artifact.name.data(),
                            static_cast<int>(first.artifact.name.size()))
                            .compareNatural(
                                juce::String::fromUTF8(
                                    second.artifact.name.data(),
                                    static_cast<int>(
                                        second.artifact.name.size())),
                                true);
    if(by_name != 0)
        return by_name < 0;
    return first.artifact.identifier < second.artifact.identifier;
}

void PatchLibrary::ReloadUser()
{
    user_entries_.clear();
    rejected_user_files_ = 0U;
    if(!user_directory_.isDirectory())
        return;

    juce::Array<juce::File> files;
    user_directory_.findChildFiles(
        files, juce::File::findFiles, false, "*");
    std::set<std::string> identifiers;
    std::set<std::string> duplicate_identifiers;
    std::vector<LibraryEntry> candidates;
    for(const auto& file : files)
    {
        if(!IsLibraryExtension(file))
            continue;
        LibraryEntry entry;
        if(!LoadUserFile(file, &entry))
        {
            ++rejected_user_files_;
            continue;
        }
        if(!identifiers.insert(entry.artifact.identifier).second)
            duplicate_identifiers.insert(entry.artifact.identifier);
        candidates.push_back(entry);
    }
    for(const auto& entry : candidates)
    {
        if(duplicate_identifiers.count(entry.artifact.identifier) != 0U)
        {
            ++rejected_user_files_;
            continue;
        }
        user_entries_.push_back(entry);
    }
    std::sort(user_entries_.begin(), user_entries_.end(), EntryLess);
}

bool PatchLibrary::LoadUserFile(const juce::File& file,
                                LibraryEntry* output) const
{
    std::vector<uint8_t> bytes;
    if(output == nullptr || !ReadLibraryFile(file, &bytes))
        return false;
    LibraryArtifact artifact;
    // A file in the user folder may only speak for a user identifier. One
    // that claims a factory or project identifier would be listed as a user
    // sound yet resolve, by identifier, to the built-in it impersonates.
    if(DecodeLibraryArtifact(bytes.data(), bytes.size(), &artifact)
       != LibraryArtifactDecodeStatus::Ok
       || !IsUserIdentifier(artifact.identifier)
       || !file.hasFileExtension(ExtensionFor(artifact.kind)))
        return false;
    LibraryEntry entry;
    entry.collection = LibraryCollection::User;
    entry.artifact = artifact;
    entry.source_file = file;
    entry.read_only = false;
    *output = entry;
    return true;
}

std::vector<const LibraryEntry*> PatchLibrary::Find(
    LibraryCollection collection,
    LibraryArtifactKind kind,
    StructureId structure) const
{
    const std::vector<LibraryEntry>* source = nullptr;
    switch(collection)
    {
        case LibraryCollection::Factory: source = &factory_entries_; break;
        case LibraryCollection::User: source = &user_entries_; break;
        case LibraryCollection::Project: source = &project_entries_; break;
    }
    std::vector<const LibraryEntry*> matches;
    if(source == nullptr)
        return matches;
    for(const auto& entry : *source)
    {
        if(entry.artifact.kind != kind)
            continue;
        if(kind == LibraryArtifactKind::Patch
           && structure != StructureId::Invalid
           && entry.artifact.program.structure_id != structure)
            continue;
        matches.push_back(&entry);
    }
    return matches;
}

const LibraryEntry* PatchLibrary::FindByIdentifier(
    const std::string& identifier) const
{
    const std::vector<LibraryEntry>* collections[] = {
        &factory_entries_,
        &user_entries_,
        &project_entries_,
    };
    for(const auto* collection : collections)
    {
        const auto found = std::find_if(
            collection->begin(),
            collection->end(),
            [&identifier](const LibraryEntry& entry) {
                return entry.artifact.identifier == identifier;
            });
        if(found != collection->end())
            return &*found;
    }
    return nullptr;
}

LibrarySaveResult PatchLibrary::SaveUserPatch(
    const std::string& name,
    const Program& program,
    const std::string& author)
{
    LibraryArtifact artifact;
    artifact.kind = LibraryArtifactKind::Patch;
    artifact.identifier = NewUserIdentifier();
    artifact.name = name;
    artifact.author = author;
    artifact.program = program;
    return SaveUserArtifact(artifact);
}

LibrarySaveResult PatchLibrary::SaveUserPerformance(
    const std::string& name,
    const protocol::PerformanceState& performance,
    const std::string& author)
{
    LibraryArtifact artifact;
    artifact.kind = LibraryArtifactKind::Performance;
    artifact.identifier = NewUserIdentifier();
    artifact.name = name;
    artifact.author = author;
    artifact.performance = performance;
    return SaveUserArtifact(artifact);
}

LibrarySaveResult PatchLibrary::OverwriteUserPatch(
    const std::string& identifier,
    const Program& program)
{
    const auto* entry = FindByIdentifier(identifier);
    if(entry == nullptr
       || entry->collection != LibraryCollection::User
       || entry->read_only
       || entry->artifact.kind != LibraryArtifactKind::Patch)
    {
        LibrarySaveResult result;
        result.status = LibraryStoreStatus::NotWritable;
        return result;
    }

    auto artifact = entry->artifact;
    artifact.program = program;
    const auto source_file = entry->source_file;
    return SaveUserArtifact(std::move(artifact), source_file);
}

LibrarySaveResult PatchLibrary::OverwriteUserPerformance(
    const std::string& identifier,
    const protocol::PerformanceState& performance)
{
    const auto* entry = FindByIdentifier(identifier);
    if(entry == nullptr
       || entry->collection != LibraryCollection::User
       || entry->read_only
       || entry->artifact.kind != LibraryArtifactKind::Performance)
    {
        LibrarySaveResult result;
        result.status = LibraryStoreStatus::NotWritable;
        return result;
    }

    auto artifact = entry->artifact;
    artifact.performance = performance;
    const auto source_file = entry->source_file;
    return SaveUserArtifact(std::move(artifact), source_file);
}

LibrarySaveResult PatchLibrary::SaveUserArtifact(
    LibraryArtifact artifact,
    const juce::File& existing_file)
{
    LibrarySaveResult result;
    std::vector<uint8_t> encoded;
    if(!IsUserIdentifier(artifact.identifier)
       || !EncodeLibraryArtifact(artifact, &encoded))
    {
        result.status = LibraryStoreStatus::InvalidArtifact;
        return result;
    }
    if(!user_directory_.isDirectory()
       && !user_directory_.createDirectory())
    {
        result.status = LibraryStoreStatus::DirectoryError;
        return result;
    }

    const bool replacing
        = existing_file != juce::File()
          && existing_file.getParentDirectory() == user_directory_
          && existing_file.hasFileExtension(ExtensionFor(artifact.kind));
    const auto target
        = replacing
              ? existing_file
              : user_directory_.getChildFile(
                    juce::String::fromUTF8(
                        artifact.identifier.data(),
                        static_cast<int>(artifact.identifier.size()))
                    + ExtensionFor(artifact.kind));
    // The temporary is removed by its destructor unless it replaced the
    // target, so every early return below leaves the old file untouched.
    juce::TemporaryFile temporary(
        target,
        user_directory_.getChildFile(
            "." + juce::Uuid().toString() + kTemporaryExtension));
    auto output = std::unique_ptr<juce::FileOutputStream>(
        temporary.getFile().createOutputStream());
    if(output == nullptr || !output->openedOk()
       || !output->write(encoded.data(), encoded.size()))
    {
        result.status = LibraryStoreStatus::WriteError;
        return result;
    }
    output->flush();
    if(output->getStatus().failed())
    {
        result.status = LibraryStoreStatus::WriteError;
        return result;
    }
    output.reset();

    // Prove the new bytes before they displace the old ones. Checking only
    // after the replacement would report the failure once the previous
    // sound was already gone.
    std::vector<uint8_t> written;
    if(!ReadLibraryFile(temporary.getFile(), &written)
       || written != encoded)
    {
        result.status = LibraryStoreStatus::VerificationError;
        return result;
    }
    if(!temporary.overwriteTargetFileWithTemporary())
    {
        result.status = LibraryStoreStatus::WriteError;
        return result;
    }

    LibraryEntry verified;
    if(!LoadUserFile(target, &verified)
       || verified.artifact.identifier != artifact.identifier)
    {
        result.status = LibraryStoreStatus::VerificationError;
        return result;
    }
    ReloadUser();
    result.status = LibraryStoreStatus::Ok;
    result.identifier = artifact.identifier;
    return result;
}

void PatchLibrary::SetProjectPerformance(
    const std::string& name,
    const protocol::PerformanceState& performance)
{
    LibraryArtifact artifact;
    artifact.kind = LibraryArtifactKind::Performance;
    artifact.identifier = "project.current-performance";
    artifact.name = name;
    artifact.performance = performance;
    std::vector<uint8_t> validated;
    if(!EncodeLibraryArtifact(artifact, &validated))
    {
        project_entries_.clear();
        return;
    }
    LibraryEntry entry;
    entry.collection = LibraryCollection::Project;
    entry.artifact = artifact;
    entry.read_only = true;
    project_entries_.assign(1U, entry);
}

} // namespace controller
} // namespace variasynth
