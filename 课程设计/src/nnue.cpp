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

bool nnueLoad(const char*path){
	if(gReady)return true;
	if(!path||!*path)return false;
	long long t0=chrono::duration_cast<chrono::milliseconds>(chrono::steady_clock::now().time_since_epoch()).count(); //2026-12-15: 去 windows.h(GetTickCount) 以便 Botzone Linux 编译
	initP3();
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
	gReady=true;
	gNnueLoadMs=(int)(chrono::duration_cast<chrono::milliseconds>(chrono::steady_clock::now().time_since_epoch()).count()-t0);
	return true;
}

bool nnueReady(){return gReady;}
//2026-12-10: 默认关. NNUE=1 开启, 权重路径取 NNUEFILE(缺省 weights.bin)
static int gNnueForce=-1; //2026-12-18: 运行时开关; -1=读环境变量
bool nnueOn(){if(gNnueForce>=0)return gNnueForce!=0;static bool v=[](){const char*e=getenv("NNUE");return e&&atoi(e)!=0;}();return v;}
void nnueSetEnabled(int on){gNnueForce=on<0?-1:(on?1:0);}

//单方向原始特征(某点某方向 48 通道 int16)
static inline const short* dirVec(int x,int y,int d,int stm){
	int idx=lineIdx(x,y,DIRR[d],DIRC[d],stm);
	if(idx<0)return 0;
	return gMap+(size_t)idx*FD;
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
		for(int i=0;i<VC;i++)s+=(double)gW1[i][o]*x[i];
		h1[o]=(s>0)?s:0.0;
	}
	for(int o=0;o<VC;o++){
		double s=gB2[o];
		for(int i=0;i<VC;i++)s+=(double)gW2[i][o]*h1[i];
		h2[o]=(s>0)?s:0.0;
	}
	double t[VC];
	for(int i=0;i<VC;i++)t[i]=x[i]+h2[i];
	for(int k=0;k<3;k++){
		double s=gB3[k];
		for(int i=0;i<VC;i++)s+=(double)gW3[i][k]*t[i];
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
	short dirv[NCELL][4][VC];  //每格每方向原始特征(只存 value 用的 ch PC..PC+VC-1)
	int   acc[NCELL][FD];      //四方向原始和
	int   flat[NCELL*VC];      //激活后(含偏置), 通道 c 对应全局 ch PC+c
	int   sum[VC];             //ch PC..PC+VC-1 的 flat 总和
};
static NAcc gAcc[3];           //下标 1=黑视角 2=白视角
static unsigned char gTouched[NCELL];
static int gTouchList[NCELL];

//由 dirv 重算一个格子的激活值, 并把 sum 的增量补上(只处理 value 用的 32 个通道)
static inline void actCell(NAcc&A,int base){
	const short*d0=A.dirv[base][0],*d1=A.dirv[base][1],*d2=A.dirv[base][2],*d3=A.dirv[base][3];
	int* o=A.flat+base*VC;
	const int*sl=gSlopeNum+PC,*bi=gBiasInt+PC;
	for(int c=0;c<VC;c++){
		int m=(d0[c]+d1[c]+d2[c]+d3[c])/4;  //注意: 必须用 /4 不能用 >>2(负数截断方向不同, 会破坏已验收的等价性)
		//2026-12-10: 32 位乘即可. |m|<=4500, slope<=68768 => 3.1e8 < 2^31, 与 64 位结果逐位相同
		int a=(m>0)?m:((m*sl[c])>>15);
		int nv=a+bi[c];
		A.sum[c]+=nv-o[c];
		o[c]=nv;
	}
}

void nnueReset(int stm){
	(void)stm;
	if(!gReady)return;
	for(int s=1;s<=2;s++){
		NAcc&A=gAcc[s];
		memset(&A,0,sizeof(NAcc));
		for(int x=1;x<=N;x++)for(int y=1;y<=N;y++){
			int base=(x-1)*N+(y-1);
			for(int d=0;d<4;d++){
				const short*p=dirVec(x,y,d,s);
				short*q=A.dirv[base][d];
				if(p){p+=PC;for(int c=0;c<VC;c++)q[c]=p[c];}
			}
		}
		for(int base=0;base<NCELL;base++)actCell(A,base);   //flat/sum 从 0 起步, 增量即绝对值
	}
}

//棋盘已改变(落子或撤子)后调用; 落子和撤子对累加器是同一个操作
//2026-12-10: 两趟式 + 预取. 瓶颈实测是 68MB 表的随机访问(每节点 88 次),
//串行"算索引->立刻拷贝"会把内存延迟全暴露出来; 先一次性算出所有索引并发预取,
//再统一拷贝, 让多次 miss 并行重叠.
struct NEnt{int base;int d;const short* p;};
void nnueUpdate(int x,int y){
	if(!gReady)return;
	static int gNoUpd=[](){const char*e=getenv("NNUE_NOUPD");return e?atoi(e):0;}(); //诊断用: 跳过累加器维护
	if(gNoUpd)return;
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
				int idx=gNoIdx?0:lineIdx(cx,cy,dr,dc,s);
				if(idx<0)continue;
				if(gMapMask)idx&=gMapMask;
				E[n].base=(cx-1)*N+(cy-1);
				E[n].d=d;
				E[n].p=gMap+(size_t)idx*FD+PC;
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
			const short*p=E[i].p;
			short*q=A.dirv[E[i].base][E[i].d];
			for(int c=0;c<VC;c++)q[c]=p[c];
			int b=E[i].base;
			if(!gTouched[b]){gTouched[b]=1;gTouchList[nt++]=b;}
		}
		for(int i=0;i<nt;i++){actCell(A,gTouchList[i]);gTouched[gTouchList[i]]=0;}
	}
}

//把 32 维输入过 MLP 得到 3 个 logit
static void fwdX(const double*x,float out3[3]){
	double h1[VC],h2[VC];
	for(int o=0;o<VC;o++){
		double s=gB1[o];
		for(int i=0;i<VC;i++)s+=(double)gW1[i][o]*x[i];
		h1[o]=(s>0)?s:0.0;
	}
	for(int o=0;o<VC;o++){
		double s=gB2[o];
		for(int i=0;i<VC;i++)s+=(double)gW2[i][o]*h1[i];
		h2[o]=(s>0)?s:0.0;
	}
	for(int k=0;k<3;k++){
		double s=gB3[k];
		for(int i=0;i<VC;i++)s+=(double)gW3[i][k]*(x[i]+h2[i]);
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
	static int gain=[](){const char*e=getenv("NNUEGAIN");int v=e?atoi(e):200;return v<1?1:v;}();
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
	double p[3];
	if(!nnueValueAcc(stm,p))return 0;
	return evalFromWinrate((p[0]-p[1]+1.0)*0.5);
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
	static int gain=[](){const char*e=getenv("NNUEGAIN");int v=e?atoi(e):200;return v<1?1:v;}();
	double ev=(double)gain*log(w/(1.0-w));
	if(ev>20000)ev=20000;
	if(ev<-20000)ev=-20000;
	return (int)ev;
}
