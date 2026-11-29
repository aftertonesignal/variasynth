    uint32_t active_by_part[kPartCount] = {};
    for(const auto& voice : voices_)
    {
        if(voice.IsActive())
            ++active_by_part[voice.Part()];
    }

    for(std::size_t index = 0; index < kVoiceCount; ++index)
    {
        if(!voices_[index].IsActive())
            return index;
    }

    auto find_oldest = [&](bool     releasing_only,
                           int32_t  exact_part,
                           uint32_t exact_part_count,
                           bool     surplus_only) {
        std::size_t candidate = kVoiceCount;
        uint64_t    oldest    = std::numeric_limits<uint64_t>::max();
        for(std::size_t index = 0; index < kVoiceCount; ++index)
        {
            const auto& voice = voices_[index];
            if(releasing_only && !voice.IsReleasing())
                continue;
            if(exact_part >= 0
               && voice.Part() != static_cast<uint8_t>(exact_part))
                continue;
            if(exact_part_count != 0U
               && active_by_part[voice.Part()] != exact_part_count)
                continue;
            if(surplus_only && active_by_part[voice.Part()] <= 1U)
                continue;
            if(voice.Age() < oldest)
            {
                candidate = index;
                oldest    = voice.Age();
            }
        }
        return candidate;
    };

    // Replacing a release tail from the requesting Part is the least audible
    // interruption and preserves Part ownership. Product starts still use the
    // same bounded replacement seam; none is a state-continuous retarget.
    std::size_t selected
        = find_oldest(true, requesting_part, 0U, false);
    if(selected < kVoiceCount)
        return selected;

    // A release tail owned by another Part is cheaper to retire than a
    // currently gated note, provided it is not that Part's last slot.
    selected = find_oldest(true, -1, 0U, true);
    if(selected < kVoiceCount)
        return selected;

    uint32_t largest_donor_count = 0;
    for(std::size_t part = 0; part < kPartCount; ++part)
    {
        if(part != requesting_part
           && active_by_part[part] > largest_donor_count)
            largest_donor_count = active_by_part[part];
    }

    // Let an underrepresented Part grow by taking from the most populated
    // donor. The slot wrapper makes this incompatible transition bounded.
    if(largest_donor_count > active_by_part[requesting_part]
       && largest_donor_count > 1U)
    {
        selected
            = find_oldest(false, -1, largest_donor_count, true);
        if(selected < kVoiceCount)
            return selected;
    }

    // At equal or greater representation, the requesting Part pays for its
    // next note by replacing its own oldest slot.
    selected = find_oldest(false, requesting_part, 0U, false);
    if(selected < kVoiceCount)
        return selected;

    selected = find_oldest(false, -1, 0U, true);
    if(selected < kVoiceCount)
        return selected;

    return find_oldest(false, -1, 0U, false);
