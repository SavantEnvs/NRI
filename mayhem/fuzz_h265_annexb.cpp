// Fuzzes video::WriteAnnexBParameterSets for H.265 (VPS/SPS/PPS writer, profile-tier-level, sub-layer ordering) and
// video::WriteAnnexBEndOfStream. Input = codec selector byte, then raw VPS, SPS, PPS descs.
#include "harness_util.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    if (size < 1 + sizeof(VideoH265VideoParameterSetDesc) + sizeof(VideoH265SequenceParameterSetDesc) + sizeof(VideoH265PictureParameterSetDesc))
        return -1;

    FuzzedDataProvider fdp(data, size);
    VideoCodec eosCodec = (VideoCodec)(fdp.ConsumeIntegral<uint8_t>() & 3); // NONE/H264/H265/AV1
    VideoH265VideoParameterSetDesc vps;
    VideoH265SequenceParameterSetDesc sps;
    VideoH265PictureParameterSetDesc pps;
    FillFrom(fdp, vps);
    FillFrom(fdp, sps);
    FillFrom(fdp, pps);

    // Pointer members are not wire data: the writer only follows them when a flag it rejects up front is set.
    VideoH265ScalingListsDesc scalingLists = {};
    VideoH265LongTermRefPicsSpsDesc longTerm = {};
    sps.shortTermRefPicSets = nullptr;
    sps.scalingLists = &scalingLists;
    sps.longTermRefPicsSps = &longTerm;
    pps.scalingLists = &scalingLists;

    VideoAnnexBParameterSetsDesc desc = {};
    desc.codec = VideoCodec::H265;
    desc.h265Vps = &vps;
    desc.h265Sps = &sps;
    desc.h265Pps = &pps;
    CheckSizeQueryThenWrite(desc, [](VideoAnnexBParameterSetsDesc& d) { return video::WriteAnnexBParameterSets(d); });

    VideoAnnexBEndOfStreamDesc eos = {};
    eos.codec = eosCodec;
    CheckSizeQueryThenWrite(eos, [](VideoAnnexBEndOfStreamDesc& d) { return video::WriteAnnexBEndOfStream(d); });
    return 0;
}
