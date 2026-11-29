#pragma once

#include <cstddef>

#include "protocol/state_protocol.hpp"

namespace variasynth
{
namespace protocol
{

/** One fixed response buffer with explicit partial-write progress. */
class SysExOutputBuffer
{
  public:
    bool Queue(const Frame& frame)
    {
        if(Active() || !EncodeSysEx(frame, &message_))
            return false;
        offset_ = 0U;
        return true;
    }

    bool Active() const { return offset_ < message_.size; }
    const uint8_t* Data() const
    {
        return Active() ? message_.bytes.data() + offset_ : nullptr;
    }
    std::size_t Remaining() const
    {
        return Active() ? message_.size - offset_ : 0U;
    }

    bool Consume(std::size_t byte_count)
    {
        if(!Active() || byte_count == 0U || byte_count > Remaining())
            return false;
        offset_ += byte_count;
        if(offset_ == message_.size)
        {
            offset_      = 0U;
            message_.size = 0U;
        }
        return true;
    }

    void Reset()
    {
        offset_       = 0U;
        message_.size = 0U;
    }

  private:
    SysExMessage message_;
    std::size_t  offset_ = 0U;
};

} // namespace protocol
} // namespace variasynth
