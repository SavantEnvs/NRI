// Fuzzes video::WriteAV1ObuHeaders (temporal delimiter + sequence header OBU, colour config, LEB128 writer).
// Input = raw VideoAV1SequenceDesc.
#include "harness_util.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    if (size < sizeof(VideoAV1SequenceDesc))
        return -1;

    FuzzedDataProvider fdp(data, size);
    VideoAV1ObuHeadersDesc desc = {};
    FillFrom(fdp, desc.sequence);

    CheckSizeQueryThenWrite(desc, [](VideoAV1ObuHeadersDesc& d) { return video::WriteAV1ObuHeaders(d); });
    return 0;
}
