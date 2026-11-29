#include "protocol/firmware_state_adapter.hpp"

namespace variasynth
{
namespace protocol
{

bool FirmwareStateAdapter::Init(const PerformanceState& initial_state,
                                uint64_t initial_revision,
                                uint32_t capability_flags)
{
    if(mailbox_.Busy())
        return false;
    return endpoint_.Init(
        initial_state, initial_revision, capability_flags);
}

AdapterReceiveResult FirmwareStateAdapter::ReceiveFrame(
    const Frame& request,
    Frame* immediate_response)
{
    if(!IsInitialized() || immediate_response == nullptr)
        return AdapterReceiveResult::InvalidArgument;
    if(mailbox_.Busy())
    {
        return endpoint_.MakeBusyResponse(request, immediate_response)
                   ? AdapterReceiveResult::ImmediateResponse
                   : AdapterReceiveResult::InvalidArgument;
    }

    PreparedUpdate prepared;
    const RequestDisposition disposition
        = endpoint_.PrepareRequest(
            request, &prepared, immediate_response);
    if(disposition == RequestDisposition::InvalidArgument)
        return AdapterReceiveResult::InvalidArgument;
    if(disposition == RequestDisposition::ImmediateResponse)
        return AdapterReceiveResult::ImmediateResponse;
    if(!mailbox_.ProducerSubmit(prepared))
    {
        return endpoint_.MakeBusyResponse(request, immediate_response)
                   ? AdapterReceiveResult::ImmediateResponse
                   : AdapterReceiveResult::InvalidArgument;
    }
    return AdapterReceiveResult::PublicationStaged;
}

bool FirmwareStateAdapter::CancelStaged(const Frame& request,
                                        Frame* response)
{
    return response != nullptr && mailbox_.ProducerCancelSubmitted()
           && endpoint_.MakeBusyResponse(request, response);
}

bool FirmwareStateAdapter::ConsumerApply(Engine& engine)
{
    const PreparedUpdate* request = nullptr;
    if(!mailbox_.ConsumerAcquire(&request) || request == nullptr)
        return false;
    PublicationResult result;
    // Channel Pressure is a volatile ordered gesture whose final value is
    // normally published at the next render. Preserve a pressure event that
    // preceded this structural token before complete publication clears the
    // deferred mask. This is one bounded voice walk and performs no parsing or
    // I/O in the Engine-owner context.
    engine.PublishPendingPressureTargets();
    // A Program update names one Part and replaces only that Part. Publishing
    // the whole stored Performance here would also overwrite every other
    // Part, and stereo motion, with their last applied values and so undo
    // control edits the player has made on them since.
    const bool one_program
        = request->request_type == MessageType::ProgramUpdateRequest
          && request->resource == ResourceKind::Program
          && request->part < 4U;
    result.published
        = one_program
              ? engine.PublishProgram(
                    request->part,
                    request->performance.programs[request->part])
              : engine.PublishPerformance(request->performance);
    return mailbox_.ConsumerPublish(result);
}

bool FirmwareStateAdapter::ConsumerReject()
{
    const PreparedUpdate* request = nullptr;
    if(!mailbox_.ConsumerAcquire(&request) || request == nullptr)
        return false;
    PublicationResult result;
    result.published = false;
    return mailbox_.ConsumerPublish(result);
}

bool FirmwareStateAdapter::PollResponse(Frame* response)
{
    if(response == nullptr)
        return false;
    const PreparedUpdate* request = nullptr;
    PublicationResult result;
    if(!mailbox_.ProducerAcquireResult(&request, &result)
       || request == nullptr)
        return false;

    const bool made_response = endpoint_.CommitPreparedUpdate(
        *request, result.published, response);
    const bool released = mailbox_.ProducerReleaseResult();
    return made_response && released;
}

} // namespace protocol
} // namespace variasynth
