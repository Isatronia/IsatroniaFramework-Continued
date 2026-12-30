#pragma once

#include <cstdint>

namespace Isatronia::Memory::Detail
{
    enum class Phase { Free, Constructing, Alive, Retiring };
    enum class Operation { Reserve, Publish, Rollback, Acquire, Release, Complete };
    enum class Action { Reject, Construct, Deliver, Return, Retain, Drop, Destroy };

    struct Slot
    {
        Phase phase = Phase::Free;
        std::uint32_t generation = 1;
        std::uint32_t owners = 0;
    };

    constexpr Action Advance(Slot& slot, Operation operation,
        std::uint32_t lastGeneration, std::uint32_t maxOwners) noexcept
    {
        switch (slot.phase)
        {
        case Phase::Free:
            if (Operation::Reserve == operation)
            {
                slot.phase = Phase::Constructing;
                return Action::Construct;
            }
            break;
        case Phase::Constructing:
            if (Operation::Publish == operation)
            {
                slot.phase = Phase::Alive;
                slot.owners = 1;
                return Action::Deliver;
            }
            if (Operation::Rollback == operation)
            {
                slot.phase = Phase::Free;
                return Action::Return;
            }
            break;
        case Phase::Alive:
            if (Operation::Acquire == operation && slot.owners < maxOwners)
            {
                ++slot.owners;
                return Action::Retain;
            }
            if (Operation::Release == operation)
            {
                if (0 != --slot.owners)
                    return Action::Drop;
                slot.phase = Phase::Retiring;
                return Action::Destroy;
            }
            break;
        case Phase::Retiring:
            if (Operation::Complete == operation)
            {
                slot.phase = Phase::Free;
                slot.generation = lastGeneration == slot.generation ? 1 : slot.generation + 1;
                return Action::Return;
            }
            break;
        }
        return Action::Reject;
    }
}
