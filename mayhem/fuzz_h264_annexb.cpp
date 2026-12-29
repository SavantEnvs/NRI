// Fuzzes video::WriteAnnexBParameterSets for H.264 (SPS/PPS Annex-B writer, SPS cropping validation, RBSP bit
// writer) behind the public VideoInterface::WriteVideoAnnexBParameterSets contract. Input = raw SPS then PPS desc.
#include "harness_util.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    if (size < sizeof(VideoH264SequenceParameterSetDesc) + sizeof(VideoH264PictureParameterSetDesc))
        return -1;

    FuzzedDataProvider fdp(data, size);
    VideoH264SequenceParameterSetDesc sps;
    VideoH264PictureParameterSetDesc pps;
    FillFrom(fdp, sps);
    FillFrom(fdp, pps);

    VideoAnnexBParameterSetsDesc desc = {};
    desc.codec = VideoCodec::H264;
    desc.h264Sps = &sps;
    desc.h264Pps = &pps;

    CheckSizeQueryThenWrite(desc, [](VideoAnnexBParameterSetsDesc& d) { return video::WriteAnnexBParameterSets(d); });
    return 0;
}
