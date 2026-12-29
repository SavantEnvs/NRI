// Fuzzes video::av1::GetEncodeDecodeInfoFromHeader (AV1 OBU walker + frame-header parser: global motion, film grain,
// tile layout, SetFrameRefs), the code VideoInterface::GetVideoAV1EncodeDecodeInfo runs on an encoder's payload
// header. Input = feedback, sequence desc, u16 payload length, payload bytes, then reference descs and the 8 saved
// frame states (zero padded when the input ends early).
#include "harness_util.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    if (size < sizeof(VideoEncodeFeedback) + sizeof(VideoAV1SequenceDesc) + 2 + 1)
        return -1;

    FuzzedDataProvider fdp(data, size);
    VideoEncodeFeedback feedback;
    VideoAV1SequenceDesc sequence;
    FillFrom(fdp, feedback);
    FillFrom(fdp, sequence);
    size_t payloadSize = fdp.ConsumeIntegral<uint16_t>();
    std::vector<uint8_t> payload = fdp.ConsumeBytes<uint8_t>(payloadSize); // exact-size heap copy: ASan sees over-reads
    uint8_t flags = fdp.ConsumeIntegral<uint8_t>();

    uint32_t referenceNum = flags & 15; // up to 15 (DECODE_REFERENCE_DESC_MAX_NUM) entries
    VideoAV1ReferenceDesc references[16] = {};
    uint8_t savedOrderHints[16][8] = {};
    for (uint32_t i = 0; i < referenceNum; i++) {
        FillFrom(fdp, references[i]);
        for (uint8_t& h : savedOrderHints[i])
            h = fdp.ConsumeIntegral<uint8_t>();
        references[i].savedOrderHints = (flags & 16) ? savedOrderHints[i] : nullptr;
    }

    VideoAV1SavedFrameState savedFrameStates[8] = {};
    for (VideoAV1SavedFrameState& s : savedFrameStates)
        FillFrom(fdp, s);

    VideoAV1EncodeDecodeInfoDesc desc = {};
    desc.feedback = &feedback;
    desc.sequence = &sequence;
    desc.encodedPayloadHeader = payload.empty() ? nullptr : payload.data();
    desc.encodedPayloadHeaderSize = payload.size();
    desc.references = referenceNum ? references : nullptr;
    desc.referenceNum = referenceNum;
    desc.savedFrameStates = (flags & 32) ? savedFrameStates : nullptr;

    static VideoAV1EncodeDecodeInfo info; // output only; reset by the callee on success
    memset(&info, 0, sizeof(info));
    video::av1::GetEncodeDecodeInfoFromHeader(desc, info);
    return 0;
}
