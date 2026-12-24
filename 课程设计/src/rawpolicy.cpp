// Raw-board policy CNN inference (C++ port of self-created PolicyCNN).
// Input: 3x15x15 planes (ch0=stm stones, ch1=opp stones, ch2=0).
// 4 conv3x3+ReLU layers of CH channels (dynamic from weights), then 1x1 head -> 225 logits.
// Weights folded with BatchNorm, exported by export_rawpolicy.py.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#ifdef _WIN32
extern "C" unsigned long GetModuleFileNameA(void*, char*, unsigned long);
#endif
#include "board.h"

namespace {
struct Conv {
    int oc, ic, kh, kw;
    std::vector<float> w; // [oc][ic][kh][kw]
    std::vector<float> b; // [oc]
    bool ok;
    Conv():oc(0),ic(0),kh(0),kw(0),ok(false){}
};
static std::vector<Conv> gC;
static bool gTried=false;

static bool loadWeights(){
    if(gTried) return gC.size()==5;
    gTried=true;
    const char* env=getenv("RAWPOLFILE");
    char buf[1024];
    const char* path=env?env:"rawpolicy_w_96c3_s2.bin";
    if(!env){
#ifdef _WIN32
        unsigned long n=GetModuleFileNameA(0,buf,1024);
        if(n>0&&n<1024){char* s=strrchr(buf,'\\');if(s){s[1]=0;strcat(buf,"rawpolicy_w_96c3_s2.bin");path=buf;}}
#endif
    }
    FILE* f=fopen(path,"rb");
    if(!f) return false;
    for(int L=0;L<5;L++){
        Conv c;
        if(fread(&c.oc,4,1,f)!=1||fread(&c.ic,4,1,f)!=1||
           fread(&c.kh,4,1,f)!=1||fread(&c.kw,4,1,f)!=1){fclose(f);return false;}
        c.w.resize((size_t)c.oc*c.ic*c.kh*c.kw);
        c.b.resize(c.oc);
        if(fread(c.w.data(),4,c.w.size(),f)!=c.w.size()||
           fread(c.b.data(),4,c.b.size(),f)!=c.b.size()){fclose(f);return false;}
        c.ok=true;
        gC.push_back(c);
    }
    fclose(f);
    return gC.size()==5;
}

// conv3x3 with pad=1 + ReLU, input in[Cin][225], output out[Cout][225]
// Equivalent fast version: weight-outer contiguous interior accumulation (13x13) + separate border.
static void conv3(const Conv& c,const float* in,float* out){
    const int S=N*N;
    const int LO=1,HI=N-2,LEN=HI-LO+1;
    for(int oc=0;oc<c.oc;oc++){
        const float* W=&c.w[(size_t)oc*c.ic*9];
        const float bias=c.b[oc];
        float* oo=&out[oc*S];
        for(int i=0;i<S;i++) oo[i]=bias;
        for(int ic=0;ic<c.ic;ic++){
            const float* win=&in[ic*S];
            for(int ky=0;ky<3;ky++)for(int kx=0;kx<3;kx++){
                const float wv=W[ic*9+ky*3+kx];
                const int dy=ky-1,dx2=kx-1,off=dy*N+dx2;
                // interior 13x13 contiguous
                for(int oy=LO;oy<=HI;oy++){
                    const float* src=win+oy*N+off+LO;
                    float* dst=oo+oy*N+LO;
                    for(int t=0;t<LEN;t++) dst[t]+=wv*src[t];
                }
                // border rows
                for(int oy=0;oy<N;oy++){
                    const int yy=oy+dy;
                    if(yy<0||yy>=N) continue;
                    const float* row=win+yy*N;
                    if(oy>=LO&&oy<=HI){
                        int xx=dx2; if(xx>=0&&xx<N) oo[oy*N]+=wv*row[xx];
                        xx=(N-1)+dx2; if(xx>=0&&xx<N) oo[oy*N+(N-1)]+=wv*row[xx];
                    }else{
                        for(int ox=0;ox<N;ox++){
                            int xx=ox+dx2;
                            if(xx>=0&&xx<N) oo[oy*N+ox]+=wv*row[xx];
                        }
                    }
                }
            }
        }
        for(int i=0;i<S;i++) if(oo[i]<0.0f) oo[i]=0.0f;
    }
}
} // namespace

bool rawPolicyRoot(int stm,float out[],int last){
    if(stm<1||stm>2) return false;
    if(!loadWeights()) return false;
    const int S=N*N;
    // channel counts come from the loaded weight file (48/96/128 all work)
    int c1=gC[0].oc, c2=gC[1].oc, c3=gC[2].oc, c4=gC[3].oc;
    static std::vector<float> a0,a1,a2,a3,a4;
    a0.assign(3*S,0.0f); a1.assign(c1*S,0.0f); a2.assign(c2*S,0.0f);
    a3.assign(c3*S,0.0f); a4.assign(c4*S,0.0f);
    for(int x=1;x<=N;x++)for(int y=1;y<=N;y++){
        int i=(x-1)*N+(y-1);
        if(bd[x][y]==stm) a0[i]=1.0f;                // ch0: stm stones
        else if(bd[x][y]) a0[S+i]=1.0f;              // ch1: opp stones
    }
    int lx=last/100,ly=last%100;
    if(1<=lx&&lx<=N&&1<=ly&&ly<=N) a0[2*S+(lx-1)*N+(ly-1)]=1.0f; // ch2: last move
    conv3(gC[0],a0.data(),a1.data());
    conv3(gC[1],a1.data(),a2.data());
    conv3(gC[2],a2.data(),a3.data());
    conv3(gC[3],a3.data(),a4.data());
    // head 1x1 conv (c4 -> 1)
    const Conv& h=gC[4];
    for(int i=0;i<S;i++){
        float s=h.b[0];
        for(int ic=0;ic<c4;ic++) s+=h.w[ic]*a4[ic*S+i];
        out[i]=s;
    }
    return true;
}
