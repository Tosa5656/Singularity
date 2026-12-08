#include "singularity/core/id.h"

#include <atomic>

namespace Singularity
{
    namespace
    {
        std::atomic<uint64_t> s_nextObjectId{1};
    }

    ObjectId GenerateObjectId()
    {
        return s_nextObjectId.fetch_add(1, std::memory_order_relaxed);
    }

    void ReserveObjectId(ObjectId id)
    {
        if (id == kInvalidObjectId)
            return;

        uint64_t current = s_nextObjectId.load(std::memory_order_relaxed);
        while (current <= id &&
               !s_nextObjectId.compare_exchange_weak(current, id + 1,
                   std::memory_order_relaxed, std::memory_order_relaxed))
        {

        }
    }
}