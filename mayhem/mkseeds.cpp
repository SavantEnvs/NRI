// Regenerates the starter seeds under mayhem/<target>/testsuite/ (run by hand, not part of the build):
//   clang++ -std=c++17 -IInclude -ISource/Shared -ISource -Imayhem mayhem/mkseeds.cpp -o /tmp/mkseeds && /tmp/mkseeds mayhem
// Layout of each seed is exactly what the matching harness consumes (raw descriptor bytes).
#include <cstdio>
#include <string>

#include "harness_util.h"

template <typename T>
static void Put(std::vector<uint8_t>& v, const T& t) {
    const uint8_t* p = (const uint8_t*)&t;
    v.insert(v.end(), p, p + sizeof(T));
}

static void Save(const std::string& root, const char* target, const char* name, const std::vector<uint8_t>& v) {
    std::string path = root + "/" + target + "/testsuite/" + name;
    FILE* f = fopen(path.c_str(), "wb");
    if (!f) { perror(path.c_str()); exit(1); }
    fwrite(v.data(), 1, v.size(), f);
    fclose(f);
}

int main(int argc, char** argv) {
    std::string root = argc > 1 ? argv[1] : "mayhem";

    { // H.264
        VideoH264SequenceParameterSetDesc sps = {};
        sps.profileIdc = 100; sps.levelIdc = 41; sps.chromaFormatIdc = 1; sps.referenceFrameNum = 1;
        sps.pictureWidthInMbsMinus1 = 119; sps.pictureHeightInMapUnitsMinus1 = 67;
        sps.flags = VideoH264SequenceParameterSetBits::FRAME_MBS_ONLY;
        VideoH264PictureParameterSetDesc pps = {};
        std::vector<uint8_t> v; Put(v, sps); Put(v, pps); Save(root, "fuzz_h264_annexb", "high_1080p", v);
        sps.flags |= VideoH264SequenceParameterSetBits::FRAME_CROPPING; sps.frameCropBottomOffset = 4;
        v.clear(); Put(v, sps); Put(v, pps); Save(root, "fuzz_h264_annexb", "high_1080p_cropped", v);
        sps.pictureOrderCountType = 1; sps.offsetForNonReferencePicture = -3; sps.frameCropLeftOffset = 600; sps.frameCropRightOffset = 400;
        v.clear(); Put(v, sps); Put(v, pps); Save(root, "fuzz_h264_annexb", "poc1_bad_crop", v);
    }
    { // H.265
        VideoH265VideoParameterSetDesc vps = {};
        vps.flags = VideoH265VideoParameterSetBits::TEMPORAL_ID_NESTING | VideoH265VideoParameterSetBits::TIMING_INFO_PRESENT;
        vps.numUnitsInTick = 1; vps.timeScale = 30; vps.profileTierLevel.generalProfileIdc = 1; vps.profileTierLevel.generalLevelIdc = 120;
        VideoH265SequenceParameterSetDesc sps = {};
        sps.chromaFormatIdc = 1; sps.pictureWidthInLumaSamples = 1920; sps.pictureHeightInLumaSamples = 1080;
        sps.log2MaxPictureOrderCountLsbMinus4 = 4; sps.log2MinLumaCodingBlockSizeMinus3 = 0; sps.log2DiffMaxMinLumaCodingBlockSize = 3;
        sps.log2MinLumaTransformBlockSizeMinus2 = 0; sps.log2DiffMaxMinLumaTransformBlockSize = 3;
        sps.maxTransformHierarchyDepthInter = 2; sps.maxTransformHierarchyDepthIntra = 2;
        sps.confWinBottomOffset = 4; sps.profileTierLevel = vps.profileTierLevel;
        VideoH265PictureParameterSetDesc pps = {};
        pps.initQpMinus26 = -3;
        for (uint8_t codec = 1; codec <= 2; codec++) {
            std::vector<uint8_t> v; v.push_back(codec); Put(v, vps); Put(v, sps); Put(v, pps);
            Save(root, "fuzz_h265_annexb", codec == 1 ? "main_1080p_eos_h264" : "main_1080p_eos_h265", v);
        }
        vps.maxSubLayersMinus1 = 2; sps.maxSubLayersMinus1 = 2; vps.flags |= VideoH265VideoParameterSetBits::SUB_LAYER_ORDERING_INFO_PRESENT;
        std::vector<uint8_t> v; v.push_back(2); Put(v, vps); Put(v, sps); Put(v, pps); Save(root, "fuzz_h265_annexb", "sublayers", v);
    }
    { // AV1 sequence
        VideoAV1SequenceDesc s = {};
        s.seqProfile = 0; s.bitDepth = 8; s.maxFrameWidthMinus1 = 1919; s.maxFrameHeightMinus1 = 1079;
        s.frameWidthBitsMinus1 = 10; s.frameHeightBitsMinus1 = 10; s.level = 8; s.subsamplingX = 1; s.subsamplingY = 1;
        s.flags = VideoAV1SequenceBits::ENABLE_ORDER_HINT | VideoAV1SequenceBits::COLOR_DESCRIPTION_PRESENT; s.orderHintBitsMinus1 = 6;
        s.colorPrimaries = 1; s.transferCharacteristics = 1; s.matrixCoefficients = 1;
        std::vector<uint8_t> v; Put(v, s); Save(root, "fuzz_av1_obu_headers", "profile0_1080p", v);
        s.seqProfile = 2; s.bitDepth = 10; s.flags |= VideoAV1SequenceBits::TIMING_INFO_PRESENT; s.timeScale = 30; s.numUnitsInDisplayTick = 1;
        s.transferCharacteristics = 13; s.matrixCoefficients = 0;
        v.clear(); Put(v, s); Save(root, "fuzz_av1_obu_headers", "profile2_identity", v);

        // AV1 frame header: feedback, sequence, u16 len, payload, flags byte, then references/states
        s.seqProfile = 0; s.bitDepth = 8; s.flags = VideoAV1SequenceBits::ENABLE_ORDER_HINT; s.orderHintBitsMinus1 = 6; s.seqForceScreenContentTools = 0; s.seqForceIntegerMv = 0;
        VideoEncodeFeedback fb = {}; fb.encodedBitstreamWrittenBytes = 4096;
        // OBU_FRAME (type 6, has_size) holding a key frame header: show_existing=0 frame_type=0 show_frame=1 ...
        std::vector<uint8_t> payload = {0x32, 0x1E, 0x10, 0x00, 0x80, 0x10, 0x20, 0x30, 0x40, 0x50, 0x60, 0x70, 0x80, 0x90, 0xA0, 0xB0,
                                        0xC0, 0xD0, 0xE0, 0xF0, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88, 0x99, 0xAA, 0xBB, 0xCC};
        v.clear(); Put(v, fb); Put(v, s); uint16_t n = (uint16_t)payload.size(); Put(v, n);
        v.insert(v.end(), payload.begin(), payload.end()); v.push_back(0x20); // flags: savedFrameStates, no refs
        Save(root, "fuzz_av1_frame_header", "key_frame", v);
        payload[2] = 0x30; // show_existing=0, frame_type=1 (inter), show_frame=1, error_resilient=0...
        v.clear(); Put(v, fb); Put(v, s); Put(v, n); v.insert(v.end(), payload.begin(), payload.end()); v.push_back(0x3F);
        VideoAV1ReferenceDesc r = {}; for (int i = 0; i < 15; i++) { r.name = (VideoAV1ReferenceName)((i % 7) + 1); r.refFrameIndex = i & 7; r.slot = i & 7; r.orderHint = i; Put(v, r); for (int k = 0; k < 8; k++) v.push_back(k); }
        Save(root, "fuzz_av1_frame_header", "inter_frame", v);
    }
    return 0;
}
