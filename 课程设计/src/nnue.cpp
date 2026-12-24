//nnue.cpp -- Rapfi 架构 NNUE 推理 (mix6 / basic-nostm / line_length=11)
//2026-12-10 从 pytorch-nnue-trainer 的导出格式逆向+实测得到:
//  索引: 11格线段 -> base3低位在前 -> 查 4*3^11 表; 四方向扫描向量见 DIRR/DIRC
//  注意 dir3(反对角) 必须反向扫描 (-1,+1), 这是实测 100% 命中的结论
//  表里存的是已经过 tanh 压缩后的值(乘了 scale), 所以这里不再做 tanh
#include<bits/stdc++.h>
#include"nnue.h"
using namespace std;

//2026-12-10: 线长可配. 感受野由架构决定(blocks = L/2-1), 所以换 L 必须重训;
//这里只负责按同一 L 解释 bin. 默认 11 与现有权重一致, 行为不变.
#ifndef NNUE_LINE_LEN
#define NNUE_LINE_LEN 11
#endif
static const int LN=NNUE_LINE_LEN;   //线段长度
static const int HALF=LN/2;         //窗口半径 (11->5, 9->4)
constexpr int pow3c(int e){return e==0?1:3*pow3c(e-1);}
static const int SHAPE=4*pow3c(LN); //4*3^L 表条目数
static const int FD=48;          //特征维 = PC+VC
static const int PC=16;          //policy 通道数
static const int VC=32;          //value 通道数

int gNnueLoadMs=0;

static unsigned char* gBin=0;
static const short* gMap=0;      //[SHAPE][FD]
static short* gVal=0;            //2026-12-19 fast: value通道精简表(SHAPE*VC short, 64B对齐)
static int gSlopeNum[FD];        //leaky 斜率 = gSlopeNum/32768
static int gBiasInt[FD];         //激活偏置(与特征同 scale)
static float gScaleBeforeMlp=0;
static float gLrSlopeSub1[VC];
//2026-12-13: policy 头(做着法排序). 结构: depthwise3x3 -> relu -> 1x1 -> leaky
static const short* gPolW=0;   //[3][3][PC] int16, 权重 = w*conv_scale*2^15
static const short* gPolB=0;   //[PC] int16, 已乘 scale
static const short* gPolF=0;   //[PC] int16, 1x1 权重
static float gPolNeg=0,gPolPos=0; //leaky 斜率(以 scale 为单位)
static float gW1[VC][VC],gB1[VC];    //w1[i][o]: in=i, out=o
static float gW2[VC][VC],gB2[VC];
static float gW3[VC][3],gB3[3];
static float gW1T[VC][VC],gW2T[VC][VC],gW3T[3][VC]; //2026-12-19 fast: 转置布局, 内循环连续读
static bool gReady=false;
static int gP3Nnue[LN+2];
//2026-12-10: 纯计时实验用. NNUE_TBLMASK 给定时把查表下标掩码到小范围,
//只是为了让 68MB 表变成"小工作集", 用来量化"表变小能省多少"——数值会错, 不要用于实战.
static int gMapMask=0;
static int gNoIdx=0;   //纯计时实验: 跳过索引计算(用 idx=0), 分离"算索引"与"拷贝+激活"的耗时

//四个方向的扫描向量(row,col): 横 竖 主对角 反对角
static const int DIRR[4]={0,1,1,-1};
static const int DIRC[4]={1,0,1,1};

static void initP3(){
	if(gP3Nnue[0])return;
	gP3Nnue[0]=1;
	for(int i=1;i<=LN+1;i++)gP3Nnue[i]=gP3Nnue[i-1]*3;
}

//格子 digit: 0空 1自己 2对手; 出界返回 -1
static inline int cellDigit(int r,int c,int stm){
	if(r<1||r>N||c<1||c>N)return -1;
	int v=bd[r][c];
	if(v==0)return 0;
	return v==stm?1:2;
}

//(x,y) 沿 (dr,dc) 的 11 格线段 -> 表索引
static inline int lineIdx(int x,int y,int dr,int dc,int stm){
	int dig[LN],ok[LN];
	for(int k=-HALF;k<=HALF;k++){
		int d=cellDigit(x+dr*k,y+dc*k,stm);
		ok[k+HALF]=(d>=0);
		dig[k+HALF]=(d<0?0:d);
	}
	int l=0;while(l<LN&&!ok[l])l++;
	int r=0;while(r<LN&&!ok[LN-1-r])r++;
	if(l>=LN)return -1;                 //整条线段都在盘外(不可能, 防御)
	int enc=0,p=0;
	for(int i=l;i<LN-r;i++){enc+=dig[i]*gP3Nnue[p];p++;}
	if(l==0&&r==0)return enc;
	if(l==0){                           //只有后端出界
		int s=0;for(int k=LN+1-r;k<=LN;k++)s+=gP3Nnue[k];
		return s+enc;
	}
	int sf=0;for(int k=0;k<=l-2;k++)sf+=gP3Nnue[k];
	if(r==0)return 2*gP3Nnue[LN]+sf+enc*gP3Nnue[l];
	int sb=0;for(int k=LN+1-r;k<=LN-1;k++)sb+=gP3Nnue[k];
	return 3*gP3Nnue[LN]+sf+sb+enc*gP3Nnue[l];
}

static void initWinTabs();
bool nnueLoad(const char*path){
	if(gReady)return true;
	if(!path||!*path)return false;
	long long t0=chrono::duration_cast<chrono::milliseconds>(chrono::steady_clock::now().time_since_epoch()).count(); //2026-12-15: 去 windows.h(GetTickCount) 以便 Botzone Linux 编译
	initP3();initWinTabs();
	FILE* f=fopen(path,"rb");
	if(!f)return false;
	fseek(f,0,SEEK_END);long n=ftell(f);fseek(f,0,SEEK_SET);
	if(n<(long)(20+SHAPE*FD*2)){fclose(f);return false;}
	gBin=(unsigned char*)malloc((size_t)n);
	if(!gBin){fclose(f);return false;}
	if(fread(gBin,1,(size_t)n,f)!=(size_t)n){fclose(f);free(gBin);gBin=0;return false;}
	fclose(f);
	unsigned int magic=0,dl=0;
	memcpy(&magic,gBin,4);
	memcpy(&dl,gBin+16,4);
	if(magic!=0xACD8CC6Au){free(gBin);gBin=0;return false;}
	size_t off=20+(size_t)dl;
	gMap=(const short*)(gBin+off);off+=(size_t)SHAPE*FD*2;
	const short* pSlope=(const short*)(gBin+off);off+=FD*2;
	const short* pBias =(const short*)(gBin+off);off+=FD*2;
	gPolW=(const short*)(gBin+off);off+=9*PC*2;   //policy_conv_weight[3][3][PC]
	gPolB=(const short*)(gBin+off);off+=PC*2;     //policy_conv_bias
	gPolF=(const short*)(gBin+off);off+=PC*2;     //policy_final_conv
	memcpy(&gPolNeg,gBin+off,4);memcpy(&gPolPos,gBin+off+4,4);off+=8; //leaky 斜率
	memcpy(&gScaleBeforeMlp,gBin+off,4);off+=4;
	memcpy(gLrSlopeSub1,gBin+off,VC*4);off+=(size_t)VC*4;
	memcpy(gW1,gBin+off,(size_t)VC*VC*4);off+=(size_t)VC*VC*4;
	memcpy(gB1,gBin+off,VC*4);off+=(size_t)VC*4;
	memcpy(gW2,gBin+off,(size_t)VC*VC*4);off+=(size_t)VC*VC*4;
	memcpy(gB2,gBin+off,VC*4);off+=(size_t)VC*4;
	memcpy(gW3,gBin+off,(size_t)VC*3*4);off+=(size_t)VC*3*4;
	off+=5*4;                           //padding
	memcpy(gB3,gBin+off,3*4);off+=3*4;
	for(int c=0;c<FD;c++){
		gSlopeNum[c]=32768+8*(int)pSlope[c];     //slope = 1 + 8*(s/32768)
		gBiasInt[c]=(int)pBias[c];
	}
	{const char*mm=getenv("NNUE_TBLMASK");if(mm)gMapMask=atoi(mm);}
	{const char*nn=getenv("NNUE_NOIDX");if(nn)gNoIdx=atoi(nn);}
	//2026-12-19 fast: value 通道拷成 64B 对齐紧凑表(每窗口恰好 1 条 cache line), 权重转置
	{
		size_t vn=(size_t)SHAPE*VC*2+64;
		unsigned char* raw=(unsigned char*)malloc(vn);
		if(raw) gVal=(short*)(((uintptr_t)raw+63)&~(uintptr_t)63);
		if(gVal) for(size_t i=0;i<(size_t)SHAPE;i++) memcpy(gVal+i*VC,gMap+i*FD+PC,(size_t)VC*2);
		for(int o=0;o<VC;o++)for(int i=0;i<VC;i++){gW1T[o][i]=gW1[i][o];gW2T[o][i]=gW2[i][o];}
		for(int k=0;k<3;k++)for(int i=0;i<VC;i++)gW3T[k][i]=gW3[i][k];
	}
	gReady=true;
	gNnueLoadMs=(int)(chrono::duration_cast<chrono::milliseconds>(chrono::steady_clock::now().time_since_epoch()).count()-t0);
	return true;
}

bool nnueReady(){return gReady;}
//2026-12-10: 默认关. NNUE=1 开启, 权重路径取 NNUEFILE(缺省 weights.bin)
static int gNnueForce=-1; //2026-12-18: 运行时开关; -1=读环境变量
bool nnueOn(){if(gNnueForce>=0)return gNnueForce!=0;static bool v=[](){const char*e=getenv("NNUE");return e&&atoi(e)!=0;}();return v;}
void nnueSetEnabled(int on){gNnueForce=on<0?-1:(on?1:0);}
static int gNnuePause=0; //2026-12-19: >0 时跳过 nnueUpdate(VCF/VCT 探针不需要神经网络评估)
void nnuePause(int on){if(on)gNnuePause++;else if(gNnuePause)gNnuePause--;}

//单方向原始特征(某点某方向 48 通道 int16)
static inline const short* dirVec(int x,int y,int d,int stm){
	int idx=lineIdx(x,y,DIRR[d],DIRC[d],stm);
	if(idx<0)return 0;
	return gMap+(size_t)idx*FD;
}
static inline const short* dirVal(int x,int y,int d,int stm){
	int idx=lineIdx(x,y,DIRR[d],DIRC[d],stm);
	if(idx<0)return 0;
	return gVal+(size_t)idx*VC;
}

void nnueFeatureDir(int stm,int d,short*out){
	if(!gReady)return;
	for(int x=1;x<=N;x++)for(int y=1;y<=N;y++){
		const short* v=dirVec(x,y,d,stm);
		int base=(x-1)*N+(y-1);
		for(int c=0;c<FD;c++)out[c*N*N+base]=v?v[c]:0;
	}
}

//四方向平均 + leaky 激活(带偏置), 结果写 flat[FD][225]
static void featureAct(int stm,int*flat){
	for(int x=1;x<=N;x++)for(int y=1;y<=N;y++){
		int acc[FD];
		for(int c=0;c<FD;c++)acc[c]=0;
		bool any=false;
		for(int d=0;d<4;d++){
			const short* v=dirVec(x,y,d,stm);
			if(!v)continue;
			any=true;
			for(int c=0;c<FD;c++)acc[c]+=v[c];
		}
		int base=(x-1)*N+(y-1);
		for(int c=0;c<FD;c++){
			int m=any?acc[c]/4:0;
			int a=(m>0)?m:(int)(((long long)m*gSlopeNum[c])>>15);
			flat[c*N*N+base]=a+gBiasInt[c];
		}
	}
}

void nnueFeature(int stm,short*out){
	if(!gReady)return;
	vector<int> flat((size_t)FD*N*N,0);
	featureAct(stm,&flat[0]);
	for(size_t i=0;i<flat.size();i++)out[i]=(short)flat[i];
}

bool nnueValueRaw(int stm,float out3[3]){
	if(!gReady)return false;
	vector<int> flat((size_t)FD*N*N,0);
	featureAct(stm,&flat[0]);
	double sum[VC];
	for(int i=0;i<VC;i++)sum[i]=0.0;
	for(int c=0;c<VC;c++){
		const int* p=&flat[(size_t)(PC+c)*N*N];
		double s=0;
		for(int i=0;i<N*N;i++)s+=p[i];
		sum[c]=s;
	}
	double x[VC];
	for(int i=0;i<VC;i++){
		double v=sum[i]/(double)(N*N)*gScaleBeforeMlp;
		x[i]=(v>0)?v:v*(1.0+gLrSlopeSub1[i]);
	}
	double h1[VC],h2[VC];
	for(int o=0;o<VC;o++){
		double s=gB1[o];
		const float* w=gW1T[o];
		for(int i=0;i<VC;i++)s+=(double)w[i]*x[i];
		h1[o]=(s>0)?s:0.0;
	}
	for(int o=0;o<VC;o++){
		double s=gB2[o];
		const float* w=gW2T[o];
		for(int i=0;i<VC;i++)s+=(double)w[i]*h1[i];
		h2[o]=(s>0)?s:0.0;
	}
	double t[VC];
	for(int i=0;i<VC;i++)t[i]=x[i]+h2[i];
	for(int k=0;k<3;k++){
		double s=gB3[k];
		const float* w=gW3T[k];
		for(int i=0;i<VC;i++)s+=(double)w[i]*t[i];
		out3[k]=(float)s;
	}
	return true;
}

bool nnueValue(int stm,double out3[3]){
	float r[3];
	if(!nnueValueRaw(stm,r))return false;
	double m=r[0]>r[1]?(r[0]>r[2]?r[0]:r[2]):(r[1]>r[2]?r[1]:r[2]);
	double e0=exp(r[0]-m),e1=exp(r[1]-m),e2=exp(r[2]-m);
	double s=e0+e1+e2;
	out3[0]=e0/s;out3[1]=e1/s;out3[2]=e2/s;
	return true;
}

//============== 增量累加器 (2026-12-10) ==============
//全量评估 68.8us/次 不能进搜索. 关键观察(实测推导, 不是猜):
//  1) 落子在 (x,y), 只影响 4 条方向线各 11 格 => 最多 41 个不同格子
//  2) 对其中 k!=0 的格子, 只有"沿该方向"的那一路分量变; 其它 3 路以它自己为中心, 完全不受影响
//     => 只需替换单个方向向量, 不必重算 4 路
//  3) 于是每次落/撤 = 44 次查表 + 41 次激活; 黑/白两套视角各一份(negamax 每层换边)
//  4) value 头只要 ch16..47 的全局和 => sum 可增量维护(O(1) 每个格子)
#define NCELL (N*N)
struct NAcc{
	short dirv[NCELL][4][VC];  //2026-12-19 fast11: per cell per dir raw row (value ch)
	int   dsum[NCELL][VC];      //2026-12-19 fast11: sum of 4 dir rows (int), updated incrementally
	int   flat[NCELL*VC];
	int   sum[VC];
};
static NAcc gAcc[3];           //下标 1=黑视角 2=白视角
static unsigned char gTouched[NCELL];
static int gTouchList[NCELL];

//由 dirv 重算一个格子的激活值, 并把 sum 的增量补上(只处理 value 用的 32 个通道)
#if defined(__x86_64__) || defined(__i386__)
#include<immintrin.h>
static int gActAvx2=-1;
static inline void actCellScalar(NAcc&A,int base);
__attribute__((target("avx2")))
static void applyRowAvx2(NAcc&A,int b,int d,const short*p){
	short*q=A.dirv[b][d];
	int*ds=A.dsum[b];
	for(int c=0;c<VC;c+=8){
		__m256i nv=_mm256_cvtepi16_epi32(_mm_loadu_si128((const __m128i*)(p+c)));
		__m256i ov=_mm256_cvtepi16_epi32(_mm_loadu_si128((const __m128i*)(q+c)));
		__m256i dv=_mm256_add_epi32(_mm256_loadu_si256((const __m256i*)(ds+c)),_mm256_sub_epi32(nv,ov));
		_mm256_storeu_si256((__m256i*)(ds+c),dv);
		_mm_storeu_si128((__m128i*)(q+c),_mm_loadu_si128((const __m128i*)(p+c)));
	}
}
__attribute__((target("avx2")))
static void actCellAvx2(NAcc&A,int base){
	const int*ds=A.dsum[base];
	int* o=A.flat+base*VC;
	const int*sl=gSlopeNum+PC;const int*bi=gBiasInt+PC;
	const __m256i three=_mm256_set1_epi32(3);
	for(int c=0;c<VC;c+=8){
		__m256i s=_mm256_loadu_si256((const __m256i*)(ds+c));
		__m256i m=_mm256_srai_epi32(_mm256_add_epi32(s,_mm256_and_si256(_mm256_srai_epi32(s,31),three)),2);
		__m256i slv=_mm256_loadu_si256((const __m256i*)(sl+c));
		__m256i negv=_mm256_srai_epi32(_mm256_mullo_epi32(m,slv),15);
		__m256i signm=_mm256_srai_epi32(m,31);
		__m256i a=_mm256_blendv_epi8(m,negv,signm);
		__m256i nv=_mm256_add_epi32(a,_mm256_loadu_si256((const __m256i*)(bi+c)));
		__m256i ov=_mm256_loadu_si256((const __m256i*)(o+c));
		__m256i sv=_mm256_add_epi32(_mm256_loadu_si256((const __m256i*)(A.sum+c)),_mm256_sub_epi32(nv,ov));
		_mm256_storeu_si256((__m256i*)(A.sum+c),sv);
		_mm256_storeu_si256((__m256i*)(o+c),nv);
	}
}
static inline void actCell(NAcc&A,int base){
	if(gActAvx2<0){__builtin_cpu_init();gActAvx2=__builtin_cpu_supports("avx2")?1:0;}
	if(gActAvx2)actCellAvx2(A,base);else actCellScalar(A,base);
}
#else
static inline void actCell(NAcc&A,int base){actCellScalar(A,base);}
#endif
static inline void applyRowScalar(NAcc&A,int b,int d,const short*p){
	short*q=A.dirv[b][d]; int*ds=A.dsum[b];
	for(int c=0;c<VC;c++){int nv=p[c];int ov=q[c];ds[c]+=nv-ov;q[c]=(short)nv;}
}
static inline void actCellScalar(NAcc&A,int base){
	const int*ds=A.dsum[base];
	int* o=A.flat+base*VC;
	const int*sl=gSlopeNum+PC,*bi=gBiasInt+PC;
	for(int c=0;c<VC;c++){
		int m=ds[c]/4;
		int a=(m>0)?m:((m*sl[c])>>15);
		int nv=a+bi[c];
		A.sum[c]+=nv-o[c];
		o[c]=nv;
	}
}

//2026-12-19 fast3: per (side,dir,cell) window index cache; refreshed line-by-line on move
static int gWinIdx[2][4][NCELL];
static int gPow3Tab[LN+4];
static int gSfTab[LN+2],gSbTab[LN+2],gS0Tab[LN+2];
static bool gWinTabInit=false;
static short gNbBase[NCELL][4][2*HALF+1]; //2026-12-19 fast7: 预计算邻格 base 下标(-1=出界), 免去每次 update 的坐标算术
static unsigned char gWinUpdCnt[NCELL][4];
static unsigned short gWinUpdCell[NCELL][4][2*HALF+1];
static int gWinUpdPow[NCELL][4][2*HALF+1];
static void initWinTabs(){
	if(gWinTabInit)return;
	gWinTabInit=true;
	initP3();
	for(int x=1;x<=N;x++)for(int y=1;y<=N;y++){
		int b=(x-1)*N+(y-1);
		for(int d=0;d<4;d++)for(int k=-HALF;k<=HALF;k++){
			int cx=x+DIRR[d]*k,cy=y+DIRC[d]*k;
			gNbBase[b][d][k+HALF]=(cx>=1&&cx<=N&&cy>=1&&cy<=N)?(short)((cx-1)*N+(cy-1)):-1;
		}
	}
	gPow3Tab[0]=1;
	for(int i=1;i<LN+4;i++)gPow3Tab[i]=gPow3Tab[i-1]*3;
	for(int l=0;l<=LN;l++){
		int sf=0;for(int k=0;k<=l-2;k++)sf+=gPow3Tab[k];gSfTab[l]=sf;
		int s0=0;for(int k=LN+1-l;k<=LN;k++)s0+=gPow3Tab[k];gS0Tab[l]=s0;
		int sb=0;for(int k=LN+1-l;k<=LN-1;k++)sb+=gPow3Tab[k];gSbTab[l]=sb;
	}
	for(int x=1;x<=N;x++)for(int y=1;y<=N;y++){
		int xb=(x-1)*N+(y-1);
		for(int d=0;d<4;d++){
			int dr=DIRR[d],dc=DIRC[d];
			int sx=x,sy=y;
			while(true){int nx=sx-dr,ny=sy-dc;if(nx<1||nx>N||ny<1||ny>N)break;sx=nx;sy=ny;}
			int cells[2*N+2],L=0,p=-1;
			for(int cx=sx,cy=sy;cx>=1&&cx<=N&&cy>=1&&cy<=N;cx+=dr,cy+=dc){
				if(cx==x&&cy==y)p=L;
				cells[L++]=(cx-1)*N+(cy-1);
			}
			int t0=p-HALF;if(t0<0)t0=0;
			int t1=p+HALF;if(t1>L-1)t1=L-1;
			int cnt=0;
			for(int t=t0;t<=t1;t++){
				int k=p-t+HALF;
				gWinUpdCell[xb][d][cnt]=(unsigned short)cells[t];
				gWinUpdPow[xb][d][cnt]=gPow3Tab[k];
				cnt++;
			}
			gWinUpdCnt[xb][d]=(unsigned char)cnt;
		}
	}
}
// refresh window indices of all cells on the line through (x,y) in dir d, side s
static void rebuildWinLine(int x,int y,int d,int s){
	int dr=DIRR[d],dc=DIRC[d];
	int sx=x,sy=y;
	while(true){
		int nx=sx-dr,ny=sy-dc;
		if(nx<1||nx>N||ny<1||ny>N)break;
		sx=nx;sy=ny;
	}
	int dig[2*N+2],cells[2*N+2],L=0;
	for(int cx=sx,cy=sy;cx>=1&&cx<=N&&cy>=1&&cy<=N;cx+=dr,cy+=dc){
		int v=bd[cx][cy];
		dig[L]=(v==0?0:(v==s?1:2));
		cells[L]=(cx-1)*N+(cy-1);
		L++;
	}
	int*dst=gWinIdx[s-1][d];
	int b0=(L-1<HALF)?(L-1):HALF;
	int enc=0;
	for(int k=b0;k>=0;k--)enc=enc*3+dig[k];
	for(int t=0;t<L;t++){
		int a=t-HALF;if(a<0)a=0;
		int b=t+HALF;if(b>L-1)b=L-1;
		int l=a-(t-HALF);
		int r=(t+HALF)-b;
		int idx;
		if(l==0&&r==0)idx=enc;
		else if(l==0)idx=gS0Tab[r]+enc;
		else if(r==0)idx=2*gPow3Tab[LN]+gSfTab[l]+enc*gPow3Tab[l];
		else idx=3*gPow3Tab[LN]+gSfTab[l]+gSbTab[r]+enc*gPow3Tab[l];
		dst[cells[t]]=idx;
		if(t+1<L){
			int na=t+1-HALF;if(na<0)na=0;
			int nb=t+1+HALF;if(nb>L-1)nb=L-1;
			if(na==a&&nb==b+1)enc+=dig[nb]*gPow3Tab[nb-a];
			else if(na==a+1&&nb==b+1)enc=(enc-dig[a])/3+dig[nb]*gPow3Tab[nb-na];
			else if(na==a+1&&nb==b)enc=(enc-dig[a])/3;
			else{enc=0;for(int k=nb;k>=na;k--)enc=enc*3+dig[k];}
		}
	}
}
void nnueReset(int stm){
	(void)stm;
	if(!gReady)return;
	initWinTabs();
	for(int s=1;s<=2;s++){
		NAcc&A=gAcc[s];
		memset(&A,0,sizeof(NAcc));
		for(int x=1;x<=N;x++)for(int y=1;y<=N;y++){
			int base=(x-1)*N+(y-1);
			for(int d=0;d<4;d++){
				const short*p=dirVal(x,y,d,s);
				short*q=A.dirv[base][d];
				if(p){for(int c=0;c<VC;c++)q[c]=p[c];}
			}
		}
		for(int d=0;d<4;d++)for(int x=1;x<=N;x++)for(int y=1;y<=N;y++){
			int idx=lineIdx(x,y,DIRR[d],DIRC[d],s);
			gWinIdx[s-1][d][(x-1)*N+(y-1)]=idx<0?0:idx;
		}
		for(int base=0;base<NCELL;base++){
			int*ds=A.dsum[base];
			for(int c=0;c<VC;c++)ds[c]=A.dirv[base][0][c]+A.dirv[base][1][c]+A.dirv[base][2][c]+A.dirv[base][3][c];
			actCell(A,base);
		}   //flat/sum 从 0 起步, 增量即绝对值
	}
}

//棋盘已改变(落子或撤子)后调用; 落子和撤子对累加器是同一个操作
//2026-12-10: 两趟式 + 预取. 瓶颈实测是 68MB 表的随机访问(每节点 88 次),
//串行"算索引->立刻拷贝"会把内存延迟全暴露出来; 先一次性算出所有索引并发预取,
//再统一拷贝, 让多次 miss 并行重叠.
struct NEnt{int base;int d;const short* p;};
static long long gCycUpd=0,gCycEval=0,gCntUpd=0,gCntEval=0;
static inline long long nRdtsc(){unsigned lo,hi;__asm__ __volatile__("rdtsc":"=a"(lo),"=d"(hi));return ((long long)hi<<32)|lo;}
static int gStat=[](){const char*e=getenv("NNUE_STAT");return e?atoi(e):0;}();
struct NNStatPrint{~NNStatPrint(){if(gStat)fprintf(stderr,"[nstat] upd_cyc=%lld upd_calls=%lld eval_cyc=%lld eval_calls=%lld\n",gCycUpd,gCntUpd,gCycEval,gCntEval);}};
static NNStatPrint gNNStatPrint;
#if defined(__x86_64__) || defined(__i386__)
struct NNEnt{const short* p; short* q; int base; int d;};
//2026-12-19 fast7: 全 AVX2 窗口拷贝(2x32B) + 预计算邻格表, 替代旧的逐项边界检查/SSE拷贝
__attribute__((target("avx2")))
static void nnueApplyAvx2(int x,int y){
	int xb=(x-1)*N+(y-1);
	NNEnt ent[2][4*(2*HALF+1)];
	int cnt[2]={0,0};
	for(int s=1;s<=2;s++){
		NNEnt*E=ent[s-1]; int n=0;
		for(int d=0;d<4;d++){
			const short* nb=gNbBase[xb][d];
			const int* wi=&gWinIdx[s-1][d][0];
			for(int j=0;j<2*HALF+1;j++){
				int b=nb[j]; if(b<0)continue;
				int idx=wi[b]; if(gMapMask)idx&=gMapMask;
				E[n].p=gVal+(size_t)idx*VC;
				E[n].q=gAcc[s].dirv[b][d];
				E[n].base=b; E[n].d=d; n++;
			}
		}
		cnt[s-1]=n;
	}
	for(int s=0;s<2;s++)for(int i=0;i<cnt[s];i++)__builtin_prefetch(ent[s][i].p,0,3);
	for(int s=1;s<=2;s++){
		NAcc&A=gAcc[s];
		NNEnt*E=ent[s-1]; int n=cnt[s-1],nt=0;
		for(int i=0;i<n;i++){
			applyRowAvx2(A,E[i].base,E[i].d,E[i].p);
			int b=E[i].base;
			if(!gTouched[b]){gTouched[b]=1;gTouchList[nt++]=b;}
		}
		for(int i=0;i<nt;i++){actCellAvx2(A,gTouchList[i]);gTouched[gTouchList[i]]=0;}
	}
}
#endif
static inline void winIdxApply(int x,int y,int color,int isPut){
	int xb=(x-1)*N+(y-1);
	int sgn=isPut?1:-1;
	int dd1=sgn*((color==1)?1:2);
	int dd2=sgn*((color==2)?1:2);
	for(int d=0;d<4;d++){
		int n=gWinUpdCnt[xb][d];
		const unsigned short*cl=gWinUpdCell[xb][d];
		const int*pw=gWinUpdPow[xb][d];
		int*w1=gWinIdx[0][d];
		int*w2=gWinIdx[1][d];
		for(int i=0;i<n;i++){
			w1[cl[i]]+=dd1*pw[i];
			w2[cl[i]]+=dd2*pw[i];
		}
	}
}
void nnueUpdate(int x,int y,int color,int isPut){
	if(!gReady)return;
	long long _t0=gStat?nRdtsc():0;
	static int gNoUpd=[](){const char*e=getenv("NNUE_NOUPD");return e?atoi(e):0;}(); //debug: skip accum update
	if(gNoUpd)return;
	if(gNnuePause){if(gStat){gCycUpd+=nRdtsc()-_t0;gCntUpd++;}return;} //2026-12-19 fast10: skip winIdxApply during pause (VCF/VCT put/undo are paired, net zero)
	winIdxApply(x,y,color,isPut); //2026-12-19: skip accum update during VCF/VCT (win idx still refreshed)
#if defined(__x86_64__) || defined(__i386__)
	if(gActAvx2<0){__builtin_cpu_init();gActAvx2=__builtin_cpu_supports("avx2")?1:0;}
	if(gActAvx2){nnueApplyAvx2(x,y);if(gStat){gCycUpd+=nRdtsc()-_t0;gCntUpd++;}return;}
#endif
	static NEnt ent[2][4*(2*HALF+1)];
	int cnt[2]={0,0};
	for(int s=1;s<=2;s++){
		NEnt*E=ent[s-1];
		int n=0;
		for(int d=0;d<4;d++){
			int dr=DIRR[d],dc=DIRC[d];
			for(int k=-HALF;k<=HALF;k++){
				int cx=x+dr*k,cy=y+dc*k;
				if(cx<1||cx>N||cy<1||cy>N)continue;
				int idx=gWinIdx[s-1][d][(cx-1)*N+(cy-1)];
				if(gMapMask)idx&=gMapMask;
				E[n].base=(cx-1)*N+(cy-1);
				E[n].d=d;
				E[n].p=gVal+(size_t)idx*VC;
				n++;
			}
		}
		cnt[s-1]=n;
	}
	for(int s=0;s<2;s++)for(int i=0;i<cnt[s];i++)__builtin_prefetch(ent[s][i].p,0,3);
	for(int s=1;s<=2;s++){
		NAcc&A=gAcc[s];
		NEnt*E=ent[s-1];
		int n=cnt[s-1],nt=0;
		for(int i=0;i<n;i++){
			applyRowScalar(A,E[i].base,E[i].d,E[i].p);
			int b=E[i].base;
			if(!gTouched[b]){gTouched[b]=1;gTouchList[nt++]=b;}
		}
		for(int i=0;i<nt;i++){actCell(A,gTouchList[i]);gTouched[gTouchList[i]]=0;}
	}
	if(gStat){gCycUpd+=nRdtsc()-_t0;gCntUpd++;}
}

//把 32 维输入过 MLP 得到 3 个 logit
#if defined(__x86_64__) || defined(__i386__)
__attribute__((target("avx2")))
static void fwdXAvx2(const double*x,float out3[3]){
	double h1[VC],h2[VC],t[VC];
	const __m256d z=_mm256_setzero_pd();
	for(int o=0;o<VC;o+=8){
		__m256d a0=_mm256_cvtps_pd(_mm_loadu_ps(gB1+o));
		__m256d a1=_mm256_cvtps_pd(_mm_loadu_ps(gB1+o+4));
		for(int i=0;i<VC;i++){
			__m256d xi=_mm256_set1_pd(x[i]);
			a0=_mm256_add_pd(a0,_mm256_mul_pd(xi,_mm256_cvtps_pd(_mm_loadu_ps(&gW1[i][o]))));
			a1=_mm256_add_pd(a1,_mm256_mul_pd(xi,_mm256_cvtps_pd(_mm_loadu_ps(&gW1[i][o+4]))));
		}
		_mm256_storeu_pd(h1+o,_mm256_max_pd(a0,z));
		_mm256_storeu_pd(h1+o+4,_mm256_max_pd(a1,z));
	}
	for(int o=0;o<VC;o+=8){
		__m256d a0=_mm256_cvtps_pd(_mm_loadu_ps(gB2+o));
		__m256d a1=_mm256_cvtps_pd(_mm_loadu_ps(gB2+o+4));
		for(int i=0;i<VC;i++){
			__m256d xi=_mm256_set1_pd(h1[i]);
			a0=_mm256_add_pd(a0,_mm256_mul_pd(xi,_mm256_cvtps_pd(_mm_loadu_ps(&gW2[i][o]))));
			a1=_mm256_add_pd(a1,_mm256_mul_pd(xi,_mm256_cvtps_pd(_mm_loadu_ps(&gW2[i][o+4]))));
		}
		_mm256_storeu_pd(h2+o,_mm256_max_pd(a0,z));
		_mm256_storeu_pd(h2+o+4,_mm256_max_pd(a1,z));
	}
	for(int i=0;i<VC;i++)t[i]=x[i]+h2[i];
	for(int k=0;k<3;k++){
		double s=gB3[k];
		for(int i=0;i<VC;i++)s+=(double)gW3[i][k]*t[i];
		out3[k]=(float)s;
	}
}
#endif
static void fwdX(const double*x,float out3[3]){
#if defined(__x86_64__) || defined(__i386__)
	if(gActAvx2<0){__builtin_cpu_init();gActAvx2=__builtin_cpu_supports("avx2")?1:0;}
	if(gActAvx2){fwdXAvx2(x,out3);return;}
#endif
	double h1[VC],h2[VC];
	for(int o=0;o<VC;o++){
		double s=gB1[o];
		const float* w=gW1T[o];
		for(int i=0;i<VC;i++)s+=(double)w[i]*x[i];
		h1[o]=(s>0)?s:0.0;
	}
	for(int o=0;o<VC;o++){
		double s=gB2[o];
		const float* w=gW2T[o];
		for(int i=0;i<VC;i++)s+=(double)w[i]*h1[i];
		h2[o]=(s>0)?s:0.0;
	}
	for(int k=0;k<3;k++){
		double s=gB3[k];
		const float* w=gW3T[k];
		for(int i=0;i<VC;i++)s+=(double)w[i]*(x[i]+h2[i]);
		out3[k]=(float)s;
	}
}

static void softmax3(const float r[3],double*out3){
	double m=r[0]>r[1]?(r[0]>r[2]?r[0]:r[2]):(r[1]>r[2]?r[1]:r[2]);
	double e0=exp(r[0]-m),e1=exp(r[1]-m),e2=exp(r[2]-m);
	double s=e0+e1+e2;
	out3[0]=e0/s;out3[1]=e1/s;out3[2]=e2/s;
}

static inline int evalFromWinrate(double w){
	if(w<1e-4)w=1e-4;
	if(w>1.0-1e-4)w=1.0-1e-4;
	static int gain=[](){const char*e=getenv("NNUEGAIN");int v=e?atoi(e):3200;return v<1?1:v;}();
	double ev=(double)gain*log(w/(1.0-w));
	if(ev>20000)ev=20000;
	if(ev<-20000)ev=-20000;
	return (int)ev;
}

bool nnueValueAcc(int stm,double out3[3]){
	if(!gReady||stm<1||stm>2)return false;
	const NAcc&A=gAcc[stm];
	double x[VC];
	for(int i=0;i<VC;i++){
		double v=(double)A.sum[i]/(double)NCELL*gScaleBeforeMlp;
		x[i]=(v>0)?v:v*(1.0+gLrSlopeSub1[i]);
	}
	float r[3];fwdX(x,r);softmax3(r,out3);
	return true;
}

int nnueEvalAcc(int stm){
	long long _t0=gStat?nRdtsc():0;
	double p[3];
	if(!nnueValueAcc(stm,p))return 0;
	int _r=evalFromWinrate((p[0]-p[1]+1.0)*0.5);
	if(gStat){gCycEval+=nRdtsc()-_t0;gCntEval++;}
	return _r;
}

//2026-12-13: 根节点 policy 头打分(只用于着法排序, 量纲无意义, 只看相对大小)
//结构与训练端一致: 4方向查表和 -> /4 -> leaky(+bias) -> depthwise3x3(pad=1,零填充)
//                  -> relu -> 1x1 -> leaky
bool nnuePolicyRoot(int stm,float out[]){
	if(!gReady||!gPolW||stm<1||stm>2)return false;
	static float pol[N*N][PC];
	static float cv[N*N][PC];
	for(int x=1;x<=N;x++)for(int y=1;y<=N;y++){
		int s[PC];
		for(int c=0;c<PC;c++)s[c]=0;
		for(int d=0;d<4;d++){
			int idx=lineIdx(x,y,DIRR[d],DIRC[d],stm);
			if(idx<0)continue;
			const short*p=gMap+(size_t)idx*FD;   //前 PC 个通道即 policy 特征
			for(int c=0;c<PC;c++)s[c]+=p[c];
		}
		float*o=pol[(x-1)*N+(y-1)];
		for(int c=0;c<PC;c++){
			int m=s[c]/4;
			int a=(m>0)?m:(int)(((long long)m*gSlopeNum[c])>>15);
			o[c]=(float)(a+gBiasInt[c]);
		}
	}
	for(int x=0;x<N;x++)for(int y=0;y<N;y++){
		float*o=cv[x*N+y];
		for(int c=0;c<PC;c++){
			long long acc=0;
			for(int dy=-1;dy<=1;dy++)for(int dx=-1;dx<=1;dx++){
				int nx=x+dx,ny=y+dy;
				if(nx<0||nx>=N||ny<0||ny>=N)continue;
				acc+=(long long)gPolW[((dy+1)*3+(dx+1))*PC+c]*(long long)pol[nx*N+ny][c];
			}
			int v=(int)(acc>>15)+(int)gPolB[c];
			o[c]=(v>0)?(float)v:0.0f;   //relu
		}
	}
	for(int i=0;i<N*N;i++){
		long long s=0;
		for(int c=0;c<PC;c++)s+=(long long)gPolF[c]*(long long)cv[i][c];
		double v=(double)s;
		out[i]=(float)(v>0?v*gPolPos:v*gPolNeg);
	}
	return true;
}

//胜率 -> 评估分: Rapfi 用 eval = 200*logit(winrate)
int nnueEval(int stm){
	double p[3];
	if(!nnueValue(stm,p))return 0;
	double w=(p[0]-p[1]+1.0)*0.5;
	if(w<1e-4)w=1e-4;
	if(w>1.0-1e-4)w=1.0-1e-4;
	static int gain=[](){const char*e=getenv("NNUEGAIN");int v=e?atoi(e):3200;return v<1?1:v;}();
	double ev=(double)gain*log(w/(1.0-w));
	if(ev>20000)ev=20000;
	if(ev<-20000)ev=-20000;
	return (int)ev;
}
