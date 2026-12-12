#include "bdefs.h"
#include "pixelformat.h"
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
}
