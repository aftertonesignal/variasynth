#include "controller_router.hpp"

#include <cstdlib>
#include <iostream>

namespace
{

using variasynth::controller::ControllerRouter;
using variasynth::controller::MidiBatch;
using variasynth::controller::ShortMidiMessage;

void Expect(bool condition, const char* message)
{
    if(condition)
        return;
    std::cerr << "FAIL: " << message << '\n';
    std::exit(1);
}

ShortMidiMessage Message(uint8_t status,
                         uint8_t one,
                         uint8_t two,
                         uint8_t size = 3U,
                         uint32_t offset = 0U)
{
    return {status, one, two, size, offset};
}

void TestChannelVoiceRouting()
{
    ControllerRouter router;
    MidiBatch batch;
    Expect(router.SetRoute(2U, 10U, batch),
           "Part 3 on MIDI channel 11 must be accepted");
    Expect(batch.Empty(), "an idle route change must not emit cleanup MIDI");

    const ShortMidiMessage messages[] = {
        Message(0x9fU, 60U, 100U, 3U, 7U),
        Message(0xbfU, 16U, 90U, 3U, 8U),
        Message(0xefU, 0U, 64U, 3U, 9U),
        Message(0xdfU, 72U, 0U, 2U, 10U),
        Message(0xcfU, 3U, 0U, 2U, 11U),
    };
    for(const auto& message : messages)
    {
        batch.Clear();
        Expect(router.Process(message, batch),
               "valid channel voice message must route");
        Expect(batch.Size() == 1U
                   && (batch[0].status & 0x0fU) == 10U
                   && batch[0].sample_offset == message.sample_offset,
               "all channel voice types must preserve data and use the mapped channel");
    }
}

void TestOwnedRouteChangeAndLateNoteOffs()
{
    ControllerRouter router;
    MidiBatch batch;
    for(uint8_t instance = 0U; instance < 2U; ++instance)
    {
        batch.Clear();
        Expect(router.Process(Message(0x90U, 60U, 100U), batch)
                   && batch.Size() == 1U,
               "repeated Part 1 note-ons must be tracked");
    }

    batch.Clear();
    Expect(router.SetRoute(1U, 9U, batch), "route change must succeed");
    Expect(batch.Size() == 1U
               && batch[0].status == 0xb0U
               && batch[0].data_one == 123U,
           "route change must clean the original Part before committing");

    batch.Clear();
    Expect(router.Process(Message(0x90U, 60U, 110U), batch)
               && batch.Size() == 1U && batch[0].status == 0x99U,
           "new same-pitch note must begin on the new Part");

    for(uint8_t stale = 0U; stale < 2U; ++stale)
    {
        batch.Clear();
        Expect(router.Process(Message(0x80U, 60U, 0U), batch)
                   && batch.Empty(),
               "late old-Part note-off must be consumed, not remapped");
    }

    batch.Clear();
    Expect(router.Process(Message(0x80U, 60U, 0U), batch)
               && batch.Size() == 1U && batch[0].status == 0x89U,
           "the new Part note-off must retain its own destination");
}

void TestPanicSequenceAndReset()
{
    ControllerRouter router;
    MidiBatch batch;
    Expect(router.Process(Message(0x90U, 64U, 100U), batch),
           "panic fixture note must start");

    batch.Clear();
    Expect(router.Panic(batch, 23U), "panic sequence must fit its batch");
    Expect(batch.Size() == 5U
               && batch[0].status == 0xb0U
               && batch[0].data_one == 120U,
           "panic must begin with channel-independent CC 120");
    for(uint8_t part = 0U; part < 4U; ++part)
    {
        Expect(batch[part + 1U].status
                       == static_cast<uint8_t>(0xb0U | part)
                   && batch[part + 1U].data_one == 123U
                   && batch[part + 1U].sample_offset == 23U,
               "panic must include legacy cleanup for every Part");
    }

    batch.Clear();
    Expect(router.Process(Message(0x80U, 64U, 0U), batch)
               && batch.Size() == 1U,
           "panic must clear ownership so later input is handled afresh");
}

void TestIncomingGlobalPanicAndValidation()
{
    ControllerRouter router;
    MidiBatch batch;
    Expect(router.Process(Message(0xbfU, 120U, 0U, 3U, 31U), batch)
               && batch.Size() == 5U && batch[0].status == 0xb0U,
           "incoming CC 120 on any channel must become global panic");

    batch.Clear();
    Expect(!router.SetRoute(4U, 0U, batch)
               && !router.SetRoute(0U, 16U, batch)
               && router.RoutePart() == 0U && batch.Empty(),
           "invalid Part must not mutate route state");
    Expect(!router.Process(Message(0xf8U, 0U, 0U, 1U), batch),
           "system messages must remain outside the channel router");
    Expect(!router.Process(Message(0x90U, 60U, 128U), batch),
           "invalid MIDI data bytes must fail closed");
}

} // namespace

int main()
{
    TestChannelVoiceRouting();
    TestOwnedRouteChangeAndLateNoteOffs();
    TestPanicSequenceAndReset();
    TestIncomingGlobalPanicAndValidation();
    std::cout << "controller_router_tests: pass\n";
    return 0;
}
