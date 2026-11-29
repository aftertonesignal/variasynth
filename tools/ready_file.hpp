#pragma once

#include <cerrno>
#include <cstddef>
#include <fcntl.h>
#include <string>
#include <unistd.h>

namespace variasynth
{
namespace tools
{

/**
 * Create a readiness marker only after a receiver or capture stream is live.
 * O_EXCL makes a stale marker a hard failure instead of a false-positive
 * handshake. The caller owns removal of the marker.
 */
inline bool SignalReady(const std::string& path)
{
    if(path.empty())
        return true;

    const std::string temporary_path
        = path + ".tmp." + std::to_string(static_cast<long long>(::getpid()));
    const int descriptor
        = ::open(temporary_path.c_str(), O_WRONLY | O_CREAT | O_EXCL, 0600);
    if(descriptor < 0)
        return false;

    constexpr char kReady[] = "ready\n";
    std::size_t    written  = 0U;
    bool           success  = true;
    while(written < sizeof(kReady) - 1U)
    {
        const ssize_t result
            = ::write(descriptor,
                      kReady + written,
                      sizeof(kReady) - 1U - written);
        if(result > 0)
        {
            written += static_cast<std::size_t>(result);
            continue;
        }
        if(result < 0 && errno == EINTR)
            continue;
        success = false;
        break;
    }
    if(::close(descriptor) != 0)
        success = false;
    const bool published
        = success && ::link(temporary_path.c_str(), path.c_str()) == 0;
    if(::unlink(temporary_path.c_str()) != 0)
    {
        if(published)
            ::unlink(path.c_str());
        return false;
    }
    return published;
}

} // namespace tools
} // namespace variasynth
