// Shared helpers for the NRI video-bitstream harnesses (struct-from-bytes).
#pragma once

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <vector>

#include <fuzzer/FuzzedDataProvider.h>

#include "SharedExternal.h" // pulls in Shared/SharedVideo.h (namespace nri::video)

using namespace nri;

// Fill a plain-data NRI descriptor from the next bytes of the input; missing bytes stay zero.
template <typename T>
static inline void FillFrom(FuzzedDataProvider& fdp, T& out) {
    memset(&out, 0, sizeof(T));
    std::vector<uint8_t> raw = fdp.ConsumeBytes<uint8_t>(sizeof(T));
    if (!raw.empty())
        memcpy(&out, raw.data(), raw.size());
}

// Contract of the Write* entry points (NRIVideo.h): "Pass dst = nullptr to query the required byte size in
// writtenSize". So a successful size query must be satisfiable by a buffer of exactly that size, must write the
// same number of bytes, and a buffer one byte too small must be rejected.
template <typename Desc, typename Fn>
static inline void CheckSizeQueryThenWrite(Desc desc, Fn write) {
    desc.dst = nullptr;
    desc.dstSize = 0;
    desc.writtenSize = 0;
    Result result = write(desc);
    if (result != Result::SUCCESS)
        return;

    uint64_t needed = desc.writtenSize;
    if (needed > (1u << 24))
        abort(); // descriptors are tiny; a huge size means the writer looped on garbage

    std::vector<uint8_t> exact(needed ? needed : 1);
    desc.dst = exact.data();
    desc.dstSize = needed;
    desc.writtenSize = 0;
    if (write(desc) != Result::SUCCESS || desc.writtenSize != needed)
        abort();

    if (needed) {
        std::vector<uint8_t> small(needed - 1 ? needed - 1 : 1);
        desc.dst = small.data();
        desc.dstSize = needed - 1;
        if (write(desc) == Result::SUCCESS)
            abort();
    }
}
