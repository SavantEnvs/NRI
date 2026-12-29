// Known-answer tests for the NRI Annex-B / AV1 OBU writers. Expected bytes come from the codec specs
// (H.264 Table 7-1 / 7.3.2.1.1, H.265 Table 7-1, AV1 5.3.1 obu_header + 5.5 sequence header), not from this code.
#include <cstdio>
#include <vector>

#include "SharedExternal.h"

using namespace nri;

static int s_pass = 0, s_fail = 0;

static void Check(const char* name, bool ok) {
    printf("%s %s\n", ok ? "PASS" : "FAIL", name);
    (ok ? s_pass : s_fail)++;
}

template <typename D, typename F>
static Result Write(D& d, std::vector<uint8_t>& out, F fn) {
    d.dst = nullptr;
    d.dstSize = 0;
    Result r = fn(d);
    if (r != Result::SUCCESS)
        return r;
    out.assign(d.writtenSize, 0xEE);
    d.dst = out.data();
    d.dstSize = out.size();
    r = fn(d);
    if (r == Result::SUCCESS && d.writtenSize != out.size())
        return Result::FAILURE;
    return r;
}

static bool Eq(const std::vector<uint8_t>& v, std::initializer_list<uint8_t> e) {
    return v.size() == e.size() && std::equal(v.begin(), v.end(), e.begin());
}

static bool StartsWith(const std::vector<uint8_t>& v, std::initializer_list<uint8_t> e) {
    return v.size() >= e.size() && std::equal(e.begin(), e.end(), v.begin());
}

int main() {
    std::vector<uint8_t> out;

    // End-of-sequence + end-of-stream NAL units
    VideoAnnexBEndOfStreamDesc eos = {};
    eos.codec = VideoCodec::H264;
    Check("h264 eos result", Write(eos, out, video::WriteAnnexBEndOfStream) == Result::SUCCESS);
    Check("h264 eos bytes (NAL 10, NAL 11)", Eq(out, {0, 0, 0, 1, 0x0A, 0x80, 0, 0, 0, 1, 0x0B, 0x80}));
    eos.codec = VideoCodec::H265;
    Check("h265 eos result", Write(eos, out, video::WriteAnnexBEndOfStream) == Result::SUCCESS);
    Check("h265 eos bytes (NAL 36, NAL 37)", Eq(out, {0, 0, 0, 1, 0x48, 0x01, 0x80, 0, 0, 0, 1, 0x4A, 0x01, 0x80}));
    eos.codec = VideoCodec::AV1;
    Check("av1 eos unsupported", Write(eos, out, video::WriteAnnexBEndOfStream) == Result::UNSUPPORTED);

    // H.264 SPS/PPS: High profile, level 4.1, 1920x1088
    VideoH264SequenceParameterSetDesc sps = {};
    sps.profileIdc = 100;
    sps.levelIdc = 41;
    sps.chromaFormatIdc = 1;
    sps.referenceFrameNum = 1;
    sps.pictureWidthInMbsMinus1 = 119;
    sps.pictureHeightInMapUnitsMinus1 = 67;
    sps.flags = VideoH264SequenceParameterSetBits::FRAME_MBS_ONLY;
    VideoH264PictureParameterSetDesc pps = {};
    VideoAnnexBParameterSetsDesc ps = {};
    ps.codec = VideoCodec::H264;
    ps.h264Sps = &sps;
    ps.h264Pps = &pps;
    Check("h264 sps/pps result", Write(ps, out, video::WriteAnnexBParameterSets) == Result::SUCCESS);
    // start code, SPS NAL header 0x67, profile_idc 100, constraint flags 0, level_idc 41,
    // then ue(sps_id=0)='1' ue(chroma=1)='010' ue(0)='1' ue(0)='1' flag0 flag0 -> 1010 1100 = 0xAC
    Check("h264 sps prefix", StartsWith(out, {0, 0, 0, 1, 0x67, 0x64, 0x00, 0x29, 0xAC}));
    bool hasPps = false;
    for (size_t i = 0; i + 4 < out.size(); i++)
        hasPps |= out[i] == 0 && out[i + 1] == 0 && out[i + 2] == 0 && out[i + 3] == 1 && out[i + 4] == 0x68;
    Check("h264 pps nal present", hasPps);

    // Valid crop: (8 + 8) * 2 < 1920; invalid crop leaves an empty picture and must be rejected
    sps.flags |= VideoH264SequenceParameterSetBits::FRAME_CROPPING;
    sps.frameCropBottomOffset = 4;
    Check("h264 valid cropping accepted", Write(ps, out, video::WriteAnnexBParameterSets) == Result::SUCCESS);
    sps.frameCropLeftOffset = 480;
    sps.frameCropRightOffset = 480; // 2 * 960 == 1920: no luma columns left
    Check("h264 empty cropped width rejected", Write(ps, out, video::WriteAnnexBParameterSets) == Result::INVALID_ARGUMENT);
    sps.frameCropLeftOffset = 0;
    sps.frameCropRightOffset = 0;
    sps.frameCropBottomOffset = 544; // 2 * 544 == 1088: no luma rows left
    Check("h264 empty cropped height rejected", Write(ps, out, video::WriteAnnexBParameterSets) == Result::INVALID_ARGUMENT);
    sps.flags &= ~VideoH264SequenceParameterSetBits::FRAME_CROPPING;
    sps.profileIdc = 66;
    Check("h264 baseline unsupported", Write(ps, out, video::WriteAnnexBParameterSets) == Result::UNSUPPORTED);
    ps.codec = VideoCodec::AV1;
    Check("param sets for av1 unsupported", Write(ps, out, video::WriteAnnexBParameterSets) == Result::UNSUPPORTED);

    // Too-small destination is rejected, not truncated
    ps.codec = VideoCodec::H264;
    sps.profileIdc = 100;
    ps.dst = nullptr;
    video::WriteAnnexBParameterSets(ps);
    uint64_t need = ps.writtenSize;
    std::vector<uint8_t> small(need - 1);
    ps.dst = small.data();
    ps.dstSize = small.size();
    Check("h264 short buffer rejected", video::WriteAnnexBParameterSets(ps) == Result::INVALID_ARGUMENT);

    // AV1: temporal delimiter OBU (type 2, has_size, size 0) then sequence header OBU (type 1)
    VideoAV1ObuHeadersDesc av1 = {};
    av1.sequence.seqProfile = 2;
    av1.sequence.bitDepth = 10;
    av1.sequence.maxFrameWidthMinus1 = 1919;
    av1.sequence.maxFrameHeightMinus1 = 1079;
    av1.sequence.frameWidthBitsMinus1 = 10;
    av1.sequence.frameHeightBitsMinus1 = 10;
    av1.sequence.level = 8;
    av1.sequence.subsamplingX = 1; // profile 2 at 10 bits is 4:2:2
    av1.sequence.subsamplingY = 0;
    Check("av1 obu result", Write(av1, out, video::WriteAV1ObuHeaders) == Result::SUCCESS);
    Check("av1 temporal delimiter + sequence header obu", StartsWith(out, {0x12, 0x00, 0x0A}) && out.size() > 4);
    Check("av1 sequence obu_size matches payload", out.size() >= 4 && out[3] == out.size() - 4 && out[3] < 0x80);
    Check("av1 seq_profile 2 in first payload bits", out.size() > 4 && (out[4] & 0xE0) == 0x40);
    av1.sequence.bitDepth = 9;
    Check("av1 bit depth 9 rejected", Write(av1, out, video::WriteAV1ObuHeaders) == Result::INVALID_ARGUMENT);

    printf("TOTAL %d PASSED %d FAILED %d\n", s_pass + s_fail, s_pass, s_fail);
    return s_fail ? 1 : 0;
}
