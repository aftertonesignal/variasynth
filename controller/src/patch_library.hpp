#pragma once

#include "library_artifact.hpp"

#include <juce_core/juce_core.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace variasynth
{
namespace controller
{

enum class LibraryCollection : uint8_t
{
    Factory,
    User,
    Project,
};

enum class LibraryStoreStatus : uint8_t
{
    Ok,
    InvalidArtifact,
    NotWritable,
    DirectoryError,
    WriteError,
    VerificationError,
};

struct LibraryEntry
{
    LibraryCollection collection = LibraryCollection::Factory;
    LibraryArtifact artifact;
    juce::File source_file;
    bool read_only = true;
};

struct LibrarySaveResult
{
    LibraryStoreStatus status = LibraryStoreStatus::InvalidArtifact;
    std::string identifier;
};

/** Host-only immutable-factory and atomically-written user library. */
class PatchLibrary
{
  public:
    explicit PatchLibrary(juce::File user_directory
                          = DefaultUserDirectory());

    static juce::File DefaultUserDirectory();

    void ReloadUser();
    std::size_t RejectedUserFileCount() const
    {
        return rejected_user_files_;
    }

    std::vector<const LibraryEntry*> Find(
        LibraryCollection collection,
        LibraryArtifactKind kind,
        StructureId structure = StructureId::Invalid) const;

    const LibraryEntry* FindByIdentifier(
        const std::string& identifier) const;

    LibrarySaveResult SaveUserPatch(const std::string& name,
                                    const Program& program,
                                    const std::string& author = {});
    LibrarySaveResult SaveUserPerformance(
        const std::string& name,
        const protocol::PerformanceState& performance,
        const std::string& author = {});
    LibrarySaveResult OverwriteUserPatch(
        const std::string& identifier,
        const Program& program);
    LibrarySaveResult OverwriteUserPerformance(
        const std::string& identifier,
        const protocol::PerformanceState& performance);

    void SetProjectPerformance(
        const std::string& name,
        const protocol::PerformanceState& performance);

  private:
    static std::vector<LibraryEntry> MakeFactoryEntries();
    static bool EntryLess(const LibraryEntry& first,
                          const LibraryEntry& second);
    /**
     * Writes one artifact, replacing `existing_file` when given. An overwrite
     * names the file the entry was loaded from, so a file the user renamed is
     * updated in place instead of gaining a second copy under the same
     * identifier, which would hide both.
     */
    LibrarySaveResult SaveUserArtifact(LibraryArtifact artifact,
                                       const juce::File& existing_file = {});
    bool LoadUserFile(const juce::File& file, LibraryEntry* output) const;

    juce::File user_directory_;
    std::vector<LibraryEntry> factory_entries_;
    std::vector<LibraryEntry> user_entries_;
    std::vector<LibraryEntry> project_entries_;
    std::size_t rejected_user_files_ = 0U;
};

} // namespace controller
} // namespace variasynth
