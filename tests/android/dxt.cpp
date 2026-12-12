#include "bdefs.h"
#include "pixelformat.h"
#include "../../platform/android/engine/texture_convert.h"
#include <cstring>
#include <cstdio>
#include <cstdlib>
void test(BPPIdent format, uint8* data, bool opaque, bool colored) {
    PFormat src, dst;
    src.Init(format,0,0,0,0);
    dst.Init(BPP_32,0xff000000,0x00ff0000,0x0000ff00,0x000000ff);
    uint32 pixels[16] = {};
    FMConvertRequest req;
    req.m_pSrcFormat=&src; req.m_pSrc=data; req.m_pDestFormat=&dst;
    req.m_pDest=(uint8*)pixels; req.m_DestPitch=16; req.m_Width=4; req.m_Height=4;
    FormatMgr mgr;
    if (mgr.ConvertPixels(&req)!=LT_OK) std::abort();
    printf("format %d pixel %08x\n", format, pixels[0]);
    if (((pixels[0]>>24)!=0) != opaque || ((pixels[0]&0xffffff)!=0) != colored) std::abort();
}
int main() {
    // Endpoint0 < endpoint1, select entry 3. DXT1 is transparent, DXT3/5 are four-color.
    uint8 dxt1[8]={0,0,255,255,255,255,255,255};
    uint8 dxt3[16]={255,255,255,255,255,255,255,255,0,0,255,255,255,255,255,255};
    uint8 dxt5[16]={255,0,0,0,0,0,0,0,0,0,255,255,255,255,255,255};
    test(BPP_S3TC_DXT1,dxt1,false,false);
    test(BPP_S3TC_DXT3,dxt3,true,true);
    test(BPP_S3TC_DXT5,dxt5,true,true);
    // Exercise the Android DTX load path with an exactly sized source block.
    // A memcpy of the destination size used to overread this allocation.
    for (BPPIdent type : {BPP_S3TC_DXT1, BPP_S3TC_DXT3, BPP_S3TC_DXT5}) {
        uint32 size = type == BPP_S3TC_DXT1 ? 8 : 16;
        uint8 *srcBytes = new uint8[size];
        std::memcpy(srcBytes, type == BPP_S3TC_DXT1 ? dxt1 : type == BPP_S3TC_DXT3 ? dxt3 : dxt5, size);
        PFormat src, dst; src.Init(type,0,0,0,0);
        dst.Init(BPP_32,0xff000000,0x00ff0000,0x0000ff00,0x000000ff);
        FormatMgr mgr; uint32 out[16] = {};
        if (!AndroidConvertTexture(mgr,srcBytes,src,4,4,(uint8*)out,dst,4,4)) std::abort();
        if (out[0] != (type == BPP_S3TC_DXT1 ? 0u : 0xffaaaaaau)) std::abort();
        uint32 scaled[4] = {};
        if (!AndroidConvertTexture(mgr,srcBytes,src,4,4,(uint8*)scaled,dst,2,2) || scaled[0] != out[0]) std::abort();
        delete[] srcBytes;
        // A too-short mip must not be read as a whole block.
        uint8 *tiny = new uint8[2]{}; uint32 one = 42;
        if (!AndroidConvertTexture(mgr,tiny,src,2,2,(uint8*)&one,dst,1,1) || one != 0) std::abort();
        delete[] tiny;
    }
    // Vector-font texture data uses ARGB4444 and generates smaller mips.
    PFormat rgba4444; rgba4444.Init(BPP_16,0xf000,0x0f00,0x00f0,0x000f);
    uint16 image[16]; for (unsigned i=0; i<16; ++i) image[i]=0xf123;
    uint16 reduced[4] = {}; FormatMgr manager;
    if (!AndroidConvertTexture(manager,(uint8*)image,rgba4444,4,4,(uint8*)reduced,rgba4444,2,2) || reduced[0] != 0xf123) std::abort();
    puts("Android DTX load and font texture conversion passed");
}
