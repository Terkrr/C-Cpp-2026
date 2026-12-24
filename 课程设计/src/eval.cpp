#include<bits/stdc++.h>
#include<emmintrin.h> //2026-12-16 simdscan: SSE2 比较 cellBest 行
using namespace std;
#include"threat.h"
#include"eval.h"
#include"nnue.h"   //2026-12-10: NNUE=1 时 evalStm 改走神经网络(累加器维护由 evOnPut/evOnUndo 挂钩)
enum{EC_FIVE,EC_O4,EC_F4,EC_D4,EC_43,EC_D3,EC_O3,EC_S3,EC_O2,EC_N}; //2026-11-25: 上移至此处, 使 initSC 可直接用 EC_* 从 gW 派生
int SC[7];
//无禁手加成权重(2026-10-26 版):黑棋武器库含双三/双四/长连(连珠禁手规则里的
//"禁手点"对无禁手规则全是杀器,人类连珠定式对黑是"带镣铐解法")。权重关系经过
//标定流水线验证(见 EVAL_CALIB.md),默认值为标定前手工值,可用 EVALW 环境变量覆盖。
//2026-11-25: 改由 initSC 从 gW 派生。原手填 30000/60000/200000 与 gW 量纲不匹配,
//使所有 "pointVal>=SC_D3" 的判定恒为假, 相关分支从未生效过。
int SC_D3=0; //双三:两路活三,对手只能堵一路
int SC_43=0; //四三:冲四逼挡后活三成,硬杀
int SC_D4=0; //双四:两条冲四必成其一,几乎必胜
static bool scInit=0;
static void initTable();  //前向声明: 定义在下方
void initSC(){
	if(scInit)return;
	//权重可从外部文件加载(标定流水线), 未指定时用上面的默认值
	const char*wp=getenv("EVALW");
	if(wp&&*wp)loadWeightsFile(wp);
	//2026-11-25: SC 必须在 EVALW 覆盖 gW 之后再派生, 否则外部权重文件不生效
	//2026-11-25: 一律从拟合权重 gW 派生。原先这里是手填"工整值"
	//(1000000/300000/10000/9000/600/300), 与 11-18 Rapfi 拟合的 gW 差 60 倍,
	//两套尺子并存使 initComb 与主评估口径不一致(旧 evalSideLine 已删)。
	SC[T_FIVE]=gW[EC_FIVE];
	SC[T_O4]  =gW[EC_O4];
	SC[T_F4]  =gW[EC_F4];
	SC[T_O3]  =gW[EC_O3];
	SC[T_S3]  =gW[EC_S3];
	SC[T_O2]  =gW[EC_O2];
	SC[T_NONE]=0;
	SC_D3=gW[EC_D3];SC_43=gW[EC_43];SC_D4=gW[EC_D4];
	initTable();
	const char*tp=getenv("EVALT");
	if(tp&&*tp)loadTableFile(tp);
	scInit=1;
}
static bool hasNear(int x,int y); //前向声明: 定义在文件下方
// ============ 9 类组合棋型 + 可标定权重 (2026-10-29) ============
// 思路: 把一个空点归到 9 类中的一类, 全盘只统计"每类有多少个点",
// 局面分 = 简单加权和 sum(cnt[k]*W[k])。好处:
//   1) 权重变成可标定参数(代替散落的 if-else 分)
//   2) 走子用的 pointVal 和评估用同一张表, "我方好点"+"挡对方好点"统一
// 默认权重 = 重构前的启发分, 保证行为与重构前一致。
//2026-11-04:回滚低阶权重(S3/O2)。归零会让172/221个空点净增量为0,候选集被整体过滤空,开局退化成depth=0兜底。
//恢复版本1基线;下废棋属评估口径问题,留给评估规则重构解决。
//2026-11-18:Rapfi监督拟合权重(闭式最小二乘,labels2 2500样本);
//测试集R2 0.277 vs 原默认0.195; 空盘随机尺50局 32:18(EVALW对照)
int gW[9]={17345,6898,2433,3692,11906,2785,1677,398,300};
//2026-11-04:Rapfi pcode 组合表:四方向棋型不压扁,直接拼索引查表;
//ctx0=行棋方 ctx1=对手方;双三/四三/双四是表里独立项,不再靠 if-else 补丁。
static int gComb[2][2401];
static bool combInit=false;
static inline int combIdx(int a,int b,int c,int d){return a*343+b*49+c*7+d;}
static void initComb(){
	if(combInit)return;combInit=true;
	for(int a=0;a<7;a++)for(int b=0;b<7;b++)for(int c=0;c<7;c++)for(int d=0;d<7;d++){
		int q[4]={a,b,c,d};sort(q,q+4);
		long long s=0;int nf=0,ns=0;
		for(int i=0;i<4;i++){
			s+=SC[q[i]];
			if(q[i]<=T_F4)nf++;
			if(q[i]<=T_O3)ns++;
		}
		long long bonus=0;
		if(ns>=2)bonus+=(long long)gW[EC_D3]*(ns-1);
		if(nf>=2)bonus+=(long long)gW[EC_D4]*(nf-1);
		if(nf&&ns>nf)bonus+=gW[EC_43];
		int id=a*343+b*49+c*7+d;
		long long va=s+bonus,vb=s+bonus/2;
		if(va>400000)va=400000;
		if(vb>400000)vb=400000;
		gComb[0][id]=(int)va;gComb[1][id]=(int)vb;
	}
}
//2026-11-04:攻防系数/先手/连接度/中心。(2026-11-11 起默认已非全关,见下方注释;PROFILE=base 才是全归零的版本3)
//2026-11-11:原AGG是gDef=200(对手软威胁打2折)+tempo=1200,过头了:用户实战能赢进攻模式,
//且探针显示AGG天元应招比默认更散、自评更差。改为温和偏攻 gDef=750/tempo=250/link=250。
//MODE=AGG 或 PROFILE=agg 开进攻模式:软潜力防守打75折,硬威胁防守满分
//PROFILE=base 退回纯版本3行为(全部新项归零),用于A/B对照
//2026-11-11:默认攻防从 1000/1000 调到 1100/900(温和偏攻 10%)。
//依据:Botzone 实战 v4 vs Whisper6 0:2,棋谱显示我方 14 手平均两两间距 3.47 vs 敌方 2.10,
//典型手如第9手(5,7)是纯挡人,改成 1100/900 后同局面改走(9,7)且评分 700->30050。
//仍保留 PROFILE=base 为 1000/1000 作固定对照尺子。
//2026-11-11:LINK 连接度默认 150。依据:真实败局局面扫描显示到最近己方子 1.64->1.55、
//"贴对手多于贴自己"的被动倾向被扭转;自对弈 30:20 -> 33:17;Rapfi 50ms 档撑住手数中位 29.5->31.5。
//CENTER 中心度实测完全无效(落点不变),保持 0。
static int gAtk=1100,gDef=900,gTempo=0,gLink=150,gCenter=0;
static bool cfgInit=false;
static void initCfg(){
	if(cfgInit)return;cfgInit=true;
	const char*p=getenv("PROFILE"),*m=getenv("MODE");
	int agg=(m&&(strcmp(m,"AGG")==0||atoi(m)==1))||(p&&strcmp(p,"agg")==0);
#ifdef AGG_MODE
	agg=1;  //forced aggressive build
#endif
	if(agg){gAtk=1120;gDef=750;gTempo=250;gLink=250;gCenter=0;}
	if(p&&strcmp(p,"base")==0){gAtk=1000;gDef=1000;gTempo=0;gLink=0;gCenter=0;}
	const char*e;
	if((e=getenv("ATK")))gAtk=atoi(e);
	if((e=getenv("DEF")))gDef=atoi(e);
	if((e=getenv("TEMPO")))gTempo=atoi(e);
	if((e=getenv("LINK")))gLink=atoi(e);
	if((e=getenv("CENTER")))gCenter=atoi(e);
}
//2026-11-05:GUI菜单切风格,直接改系数,不依赖环境变量与initCfg首次调用时机
void evSetAggMode(int on){
	initCfg();
	if(on){gAtk=1120;gDef=750;gTempo=250;gLink=250;gCenter=0;}
	else{gAtk=1100;gDef=900;gTempo=0;gLink=150;gCenter=0;}
}
static long long evHi[3],evLo[3],evHiCnt[3],evLink[3],evCtr[3];
static long long cmbA[3],cmbB[3];
static inline int linkAt(int x,int y,int c){
	int n=0;
	for(int ax=-1;ax<=1;ax++)for(int ay=-1;ay<=1;ay++){
		if(!ax&&!ay)continue;
		int nx=x+ax,ny=y+ay;
		if(nx<1||nx>N||ny<1||ny>N)continue;
		if(bd[nx][ny]==c)n++;
	}
	return n;
}
static inline int linkPrev(int x,int y,int c){
	static const int d[4][2]={{-1,-1},{-1,0},{-1,1},{0,-1}};
	int n=0;
	for(int i=0;i<4;i++){
		int nx=x+d[i][0],ny=y+d[i][1];
		if(nx>=1&&nx<=N&&ny>=1&&ny<=N&&bd[nx][ny]==c)n++;
	}
	return n;
}
static inline int ctrAt(int x,int y){return 14-abs(x-8)-abs(y-8);}
static void rebuildShape(){
	evLink[1]=evLink[2]=evCtr[1]=evCtr[2]=0;
	for(int x=1;x<=N;x++)for(int y=1;y<=N;y++){
		int c=bd[x][y];if(!c)continue;
		evLink[c]+=linkPrev(x,y,c);
		evCtr[c]+=ctrAt(x,y);
	}
}


static int classifyPoint(int x,int y,int c){
	int best=T_NONE,f4=0,o3=0;
	for(int d=0;d<4;d++){
		int t=typeDir(x,y,d,c);
		if(t<best)best=t;              //enum 越小越强
		if(t==T_O4||t==T_F4)f4++;
		if(t==T_O3)o3++;
	}
	if(best==T_NONE)return EC_N;
	if(best<=T_O4)return best==T_FIVE?EC_FIVE:EC_O4;
	if(f4>=2)return EC_D4;             //双四
	if(f4&&o3)return EC_43;            //四三
	if(o3>=2)return EC_D3;             //双三
	if(best==T_F4)return EC_F4;
	if(best==T_O3)return EC_O3;
	if(best==T_S3)return EC_S3;
	return EC_O2;
}
int classifyPointPub(int x,int y,int c){return classifyPoint(x,y,c);}
//统计全部空点 (我方类,对方类) 的分布, 供标定流水线使用
void evalPairCounts(int cnt[10][10]){
	for(int i=0;i<10;i++)for(int j=0;j<10;j++)cnt[i][j]=0;
	int x0,x1,y0,y1;scanRange(x0,x1,y0,y1,2);
	for(int x=x0;x<=x1;x++)for(int y=y0;y<=y1;y++){
		if(bd[x][y]||!hasNear(x,y))continue;
		cnt[classifyPoint(x,y,1)][classifyPoint(x,y,2)]++;
	}
}
// ---- 二维表: 每格分值 = f(我方棋型, 对方棋型) ----
// 为什么需要这张表: 一维权重表表达不了"我的活三被对方的冲四牵制时一文不值"。
// Rapfi 用的就是这种"每格 f(自己 pattern4, 对方 pattern4)"的二元表, 结构相同。
// 默认 gT[i][j]=gW[i], 此时二维表退化为一维表(零路径), 标定后为全二维表。
int gT[10][10];
int gTableMode=0;   //0=退化(一维, 快路径)  1=启用二维表(含攻防交叉, 慢一点)
static bool tInit=false;
static void initTable(){
	for(int i=0;i<10;i++)for(int j=0;j<10;j++)gT[i][j]=(i<9?gW[i]:0);
	tInit=true;
}
//从文件读 10x10 表(行优先), 未覆盖的项保留默认
bool loadTableFile(const char*path){
	FILE*f=fopen(path,"r");
	if(!f)return false;
	if(!tInit)initTable();
	int v,n=0;
	while(n<100&&fscanf(f,"%d",&v)==1){gT[n/10][n%10]=v;n++;}
	fclose(f);
	if(n==100)gTableMode=1;
	return n==100;
}

//统计方式: 每侧"可下空点"按其最强棋型和组合归类, 逐点累加。
//旧实现直接把空点累加 pointVal: 同一个点同时属于我方活三和对方活三时,
//两个点都各算一遍, 分类统计可避免重复(校准用, 不在搜索热路径)。
void evalFeatures(int c,int cnt[9]){
	for(int k=0;k<9;k++)cnt[k]=0;
	int x0,x1,y0,y1;scanRange(x0,x1,y0,y1,2);
	for(int x=x0;x<=x1;x++)for(int y=y0;y<=y1;y++){
		if(bd[x][y]||!hasNear(x,y))continue;
		int k=classifyPoint(x,y,c);
		if(k<EC_N)cnt[k]++;
	}
}
//格式: 9 个权重(顺序: 五/O4/F4/双四/四三/双三/O3/S3/O2)
bool loadWeightsFile(const char*path){
	FILE*f=fopen(path,"r");
	if(!f)return false;
	int w[9];int n=0;
	while(n<9&&fscanf(f,"%d",&w[n])==1)n++;
	fclose(f);
	if(n<9)return false;
	for(int k=0;k<9;k++)gW[k]=w[k];
	return true;
}

// ============ 增量评估缓存 (2026-10-30, 思路抄自 Rapfi) ============
// 每个空格缓存: [双方各4方向的棋型码] + [单方向最强棋型 pointType] + [组合类别]
// 落子只影响"过该点的 4 条线上距离<=4 的格子"(最多 32 格), 且每格只需重算 1 个方向
// 的棋型码(其余 3 个方向缓存仍然有效)。全盘分值 = 运行总和, evaluate() 从
// O(全盘扫描~上千次 typeDir) 降为 O(1)。数学上与"每步全量重算"完全等价:
//   - 距离可达性: 落子 P 改变 Q 的 typeDir(Q,d,c) 当且仅当 Q 在 P 的 d 方向
//     |偏移|<=5(Q 与 P 之间的棋子全是 c 时 len 才会变, len>=5 已饱和为 T_FIVE)
//   - 其余 3 个方向的线不经过 P, 缓存不变
// EVCHK=1 时每次搜索结束做全量自检(缓存 vs 重算), 保证增量不错位。

//2026-11-04:计分对象改为"已成型连线"(PROFILE=threat),空点假想潜力不再计分。
//每条线只从段头计一次,按段长与两端通透查表;增量只重算经过落子点的4条线。
static long long segLineV[4][25][25][3];
static long long segScore[3];
static bool segValid=false;
static bool segMode(){
	static bool v=[](){const char*p=getenv("PROFILE");return p&&strcmp(p,"threat")==0;}();
	return v;
}
static bool fullMode(){
	static bool v=[](){const char*p=getenv("PROFILE");return p&&strcmp(p,"full")==0;}();
	return v;
}
//2026-11-07:默认档不读 segScore/cmbA/cmbB,跳过其增量维护(严格等价)。
//有读者的条件:threat/full 档需要 seg;full 档需要 comb;EVCHK 自检两者都要。
static bool needSeg(){
	static bool v=[](){
		const char*p=getenv("PROFILE");
		bool r=p&&(strcmp(p,"threat")==0||strcmp(p,"full")==0);
		return r||getenv("EVCHK")!=NULL;
	}();
	return v;
}
static bool needComb(){
	static bool v=[](){
		const char*p=getenv("PROFILE");
		bool r=p&&strcmp(p,"full")==0;
		return r||getenv("EVCHK")!=NULL;
	}();
	return v;
}
static inline int segVal(int len,int op){
	if(len>=5)return 1000000;
	static const int T[4][4]={
		{0,8,8,20},
		{0,60,60,300},
		{0,600,600,9000},
		{0,10000,10000,300000}
	};
	return T[len-1][op];
}
static void segCalcLine(int sx,int sy,int d,long long&r1,long long&r2){
	r1=r2=0;
	int a[20],n=0,x=sx,y=sy;
	while(x>=1&&x<=N&&y>=1&&y<=N){a[n++]=bd[x][y];x+=dx[d];y+=dy[d];}
	for(int i=0;i<n;){
		int c=a[i];
		if(!c){i++;continue;}
		int j=i;while(j<n&&a[j]==c)j++;
		int op=0;
		if(i>0&&a[i-1]==0)op|=1;
		if(j<n&&a[j]==0)op|=2;
		int v=segVal(j-i,op);
		if(c==1)r1+=v;else r2+=v;
		i=j;
	}
}
static inline void segHead(int x,int y,int d,int&sx,int&sy){
	sx=x;sy=y;
	while(1){
		int nx=sx-dx[d],ny=sy-dy[d];
		if(nx<1||nx>N||ny<1||ny>N)break;
		sx=nx;sy=ny;
	}
}
static void segRebuild(){
	if(!needSeg())return; //无读者:保持 segValid=false,segTouch 自动早退
	segScore[1]=segScore[2]=0;
	for(int d=0;d<4;d++)for(int x=1;x<=N;x++)for(int y=1;y<=N;y++){
		int px=x-dx[d],py=y-dy[d];
		if(px>=1&&px<=N&&py>=1&&py<=N)continue;
		long long r1,r2;segCalcLine(x,y,d,r1,r2);
		segLineV[d][x][y][1]=r1;segLineV[d][x][y][2]=r2;
		segScore[1]+=r1;segScore[2]+=r2;
	}
	segValid=true;
}
static void segTouch(int x,int y){
	if(!segValid)return;
	for(int d=0;d<4;d++){
		int sx,sy;segHead(x,y,d,sx,sy);
		long long r1,r2;segCalcLine(sx,sy,d,r1,r2);
		segScore[1]+=r1-segLineV[d][sx][sy][1];
		segScore[2]+=r2-segLineV[d][sx][sy][2];
		segLineV[d][sx][sy][1]=r1;segLineV[d][sx][sy][2]=r2;
	}
}
static bool segSelfCheck(){
	if(!segValid)return true;
	long long s1=0,s2=0;
	for(int d=0;d<4;d++)for(int x=1;x<=N;x++)for(int y=1;y<=N;y++){
		int px=x-dx[d],py=y-dy[d];
		if(px>=1&&px<=N&&py>=1&&py<=N)continue;
		long long r1,r2;segCalcLine(x,y,d,r1,r2);
		if(r1!=segLineV[d][x][y][1]||r2!=segLineV[d][x][y][2])return false;
		s1+=r1;s2+=r2;
	}
	return s1==segScore[1]&&s2==segScore[2];
}

static unsigned char cellT[2][25][25][4]; //2026-12-15: 0..6 只需 1 字节; 压缩缓存占用(cellT 20KB->5KB)
//cellT[c-1][x][y][d] = typeDir(x,y,d,c)
static unsigned char cellBest[2][25][25]; //= pointType(x,y,c)(四方向取最强)
//2026-11-25: "cellBest[c]==T_FIVE 的空格"个数。evFivePointBoth/Count 原来每
//静搜节点扫 225 格只为数这个, 改成随 cellBest 增量维护后是 O(1)。
//它是 cellBest 的纯函数: 只要 cellBest 写入点全部同步, 新鲜度与原来完全一致。
static int evFiveCnt[3];
static unsigned char cellC[2][25][25]; //= classifyPoint 组合类别(EC_*)
static short cellPC[2][25][25];    //2026-12-02: = 四方向组合码(210 档), 与 cellC 同步维护

//2026-12-02: 点级四方向组合码(结构照 Rapfi 的 PCODE)。
//动机: 现有 gW 只按"四方向归约成 1 个类"计权重, 组合信息在归约时被丢掉;
//Rapfi 是每格取四方向线型组合码查表(EVALS[3876])。我们 7 类 x 4 方向去重后 210 档。
//默认关闭(EVALPC 不设), 且退化表与 gW+classFrom 逐值相同 -> 开启也不改行为, 只等拟合权重。
enum{PC_N=210};
static int gPC[PC_N];
static short pcTab[7][7][7][7];
static bool pcIdxBuilt=false,pcEnsured=false;
static void pcBuildIdx(){
	if(pcIdxBuilt)return;pcIdxBuilt=true;
	int cnt=0;
	for(int a=0;a<7;a++)for(int b=a;b<7;b++)for(int c=b;c<7;c++)for(int d=c;d<7;d++){
		pcTab[a][b][c][d]=pcTab[a][b][d][c]=pcTab[a][c][b][d]=pcTab[a][c][d][b]=(short)cnt;
		pcTab[a][d][b][c]=pcTab[a][d][c][b]=pcTab[b][a][c][d]=pcTab[b][a][d][c]=(short)cnt;
		pcTab[b][c][a][d]=pcTab[b][c][d][a]=pcTab[b][d][a][c]=pcTab[b][d][c][a]=(short)cnt;
		pcTab[c][a][b][d]=pcTab[c][a][d][b]=pcTab[c][b][a][d]=pcTab[c][b][d][a]=(short)cnt;
		pcTab[c][d][a][b]=pcTab[c][d][b][a]=pcTab[d][a][b][c]=pcTab[d][a][c][b]=(short)cnt;
		pcTab[d][b][a][c]=pcTab[d][b][c][a]=pcTab[d][c][a][b]=pcTab[d][c][b][a]=(short)cnt;
		cnt++;
	}
}
//四方向线型 -> 210 档组合码(与方向顺序无关)
static inline int pcCode(const unsigned char*t){
	int q[4]={t[0],t[1],t[2],t[3]};
	sort(q,q+4);
	return pcTab[q[0]][q[1]][q[2]][q[3]];
}
static void pcEnsure(); //前置声明: 定义在 classFrom 之后(要用它折回 9 类)
static bool pcOn(){ static bool v=(getenv("EVALPC")!=NULL); return v; }
//2026-11-04:单空点价值拆成硬威胁(FIVE..O3)/软潜力(S3/O2)两组;活三双三必须应,不参与打折
static long long evScore=0;
struct CellV{long long hi[3],lo[3],nh[3],ca[3],cb[3];};
static inline CellV cellV(int x,int y){
	CellV v;memset(&v,0,sizeof(v));
	for(int c=1;c<=2;c++){
		int k=cellC[c-1][x][y];
		long long val;
		if(pcOn()){ pcEnsure(); val=(k<EC_N)?gPC[cellPC[c-1][x][y]]:0; }
		else if(!gTableMode)val=k<EC_N?gW[k]:0;
		else val=gT[cellC[c-1][x][y]][cellC[2-c][x][y]];
		if(k<=EC_O3)v.hi[c]=val;else v.lo[c]=val;
		if(k<=EC_43)v.nh[c]=val>0?1:0;
		if(needComb()){
			int id=combIdx(cellT[c-1][x][y][0],cellT[c-1][x][y][1],cellT[c-1][x][y][2],cellT[c-1][x][y][3]);
			v.ca[c]=gComb[0][id];v.cb[c]=gComb[1][id];
		}
	}
	return v;
}
static inline void evApply(int x,int y,const CellV&o){
	CellV n=cellV(x,y);
	evScore+=(n.hi[1]+n.lo[1]-n.hi[2]-n.lo[2])-(o.hi[1]+o.lo[1]-o.hi[2]-o.lo[2]);
	evHi[1]+=n.hi[1]-o.hi[1];evLo[1]+=n.lo[1]-o.lo[1];
	evHi[2]+=n.hi[2]-o.hi[2];evLo[2]+=n.lo[2]-o.lo[2];
	evHiCnt[1]+=n.nh[1]-o.nh[1];evHiCnt[2]+=n.nh[2]-o.nh[2];
	if(needComb())for(int c=1;c<=2;c++){cmbA[c]+=n.ca[c]-o.ca[c];cmbB[c]+=n.cb[c]-o.cb[c];}
}
static bool evValid=false;        //缓存是否有效(无效时 evaluate 自动全量重建)
static bool incMode(){
	static bool v=getenv("EVALINC")==NULL||atoi(getenv("EVALINC"))!=0;
	return v;
}
//从缓存的 4 方向棋型码推出组合类别, 逻辑与 classifyPoint 完全一致
static inline int classFrom(int best,int f4,int o3){
	if(best==T_NONE)return EC_N;
	if(best<=T_O4)return best==T_FIVE?EC_FIVE:EC_O4;
	if(f4>=2)return EC_D4;
	if(f4&&o3)return EC_43;
	if(o3>=2)return EC_D3;
	if(best==T_F4)return EC_F4;
	if(best==T_O3)return EC_O3;
	if(best==T_S3)return EC_S3;
	return EC_O2;
}
//2026-12-15: calcBC 四方向循环查表化: 4 个棋型码(0..6) -> (best, class) 直查 2401 项表
static unsigned char gBCTbl[2401],gCCTbl[2401];
static bool bcTblInit=false;
static void initBCTbl(){
	if(bcTblInit)return;bcTblInit=true;
	for(int a=0;a<7;a++)for(int b=0;b<7;b++)for(int c=0;c<7;c++)for(int d=0;d<7;d++){
		int q[4]={a,b,c,d};
		int best=T_NONE,f4=0,o3=0;
		for(int i=0;i<4;i++){
			int v=q[i];
			if(v<best)best=v;
			if(v==T_O4||v==T_F4)f4++;
			if(v==T_O3)o3++;
		}
		int id=a*343+b*49+c*7+d;
		gBCTbl[id]=(unsigned char)best;
		gCCTbl[id]=(unsigned char)classFrom(best,f4,o3);
	}
}
//2026-12-02: 退化表=组合码按 classFrom 折回 9 类再取 gW, 保证"开启但未拟合"与现状逐值相同
static void pcEnsure(){
	if(pcEnsured)return;pcEnsured=true;
	pcBuildIdx();
	for(int a=0;a<7;a++)for(int b=0;b<7;b++)for(int c=0;c<7;c++)for(int d=0;d<7;d++){
		int q[4]={a,b,c,d};sort(q,q+4);
		int best=T_NONE,f4=0,o3=0;
		for(int i=0;i<4;i++){
			if(q[i]<best)best=q[i];
			if(q[i]==T_O4||q[i]==T_F4)f4++;
			if(q[i]==T_O3)o3++;
		}
		int k=classFrom(best,f4,o3);
		gPC[pcTab[a][b][c][d]]=(k<EC_N)?gW[k]:0;
	}
	//EVALPCW=文件: 每行 "码 分值", 覆盖对应档(拟合结果从这里灌进来)
	const char*f=getenv("EVALPCW");
	if(!f)return;
	FILE*fp=fopen(f,"r");
	if(!fp){fprintf(stderr,"[pcw] cannot open %s\n",f);return;}
	int code,val,n=0;
	while(fscanf(fp,"%d %d",&code,&val)==2){
		if(code>=0&&code<PC_N){gPC[code]=val;n++;}
	}
	fclose(fp);
	fprintf(stderr,"[pcw] loaded %d entries from %s\n",n,f);
}

//2026-11-25: 一次扫 4 方向同时得到 best/f4/o3 并写回 cellBest/cellC。
//原实现分两个函数各扫一遍(共 8 次方向检查, 两函数已于 11-25 清理),
//合并成 2 次。evOnPut/evOnUndo 的 40 格循环里每个"棋型真的变了"的格子都走
//这条路径, 是 profile 里最大的 self time 来源。判定式与原来逐字相同。
static inline void calcBC(int c,int x,int y){
	const unsigned char*t=cellT[c-1][x][y];
	int id=t[0]*343+t[1]*49+t[2]*7+t[3];
	int best=gBCTbl[id];
	unsigned char&cb=cellBest[c-1][x][y];
	if(cb==T_FIVE)evFiveCnt[c]--; //成五点计数跟着 cellBest 一起动
	cb=best;
	if(best==T_FIVE)evFiveCnt[c]++;
	cellC[c-1][x][y]=gCCTbl[id];
	if(pcOn())cellPC[c-1][x][y]=(short)pcCode(cellT[c-1][x][y]); //2026-12-15: EVALPC 默认关时 pcCode(4元素sort)纯白算
}
//重算一个空格的缓存(4方向全算)并修正运行总和
static inline void evRefreshCell(int x,int y){
	CellV old=cellV(x,y);
	for(int c=1;c<=2;c++){
		for(int d=0;d<4;d++)cellT[c-1][x][y][d]=typeDirCached(x,y,d,c); //查码表 O(1), 不再重新编码 11 格
		calcBC(c,x,y); //best+class 一遍算出(原来分两次扫同样的 4 方向)
	}
	evApply(x,y,old);
}
//2026-12-15: 默认配置(pc/gT/comb 全关)下的增量评分快版: 直接按类别差加减 evHi/evLo/evHiCnt/evScore,
//不构造 CellV(120B memset+拷贝). 语义与 cellV/evApply 的默认分支逐项相同.
static inline void evScoreDelta(int c,int k,int sign){
	long long val=(k<EC_N)?gW[k]:0;
	if(k<=EC_O3)evHi[c]+=sign*val;else evLo[c]+=sign*val;
	if(k<=EC_43)evHiCnt[c]+=sign*(val>0?1:0);
	if(c==1)evScore+=sign*val;else evScore-=sign*val;
}
static inline bool evFastMode(){return !gTableMode&&!pcOn()&&!needComb();}
//只重算一个空格在方向 d 上的缓存(其余 3 方向未受本次落子影响)
static inline void evRefreshDir(int x,int y,int d){
	//快速跳过: 该方向棋型没变时, 单方向类别与总分会完全相同, 无需重算。
	//落一子对"距离 3~5 的格子"多数情况下棋型不变(本来就是 T_NONE 或低阶), 实测能省掉大部分开销。
	int tb=typeDirCached(x,y,d,1),tw=typeDirCached(x,y,d,2);
	int ch0=cellT[0][x][y][d]!=tb,ch1=cellT[1][x][y][d]!=tw;
	if(!ch0&&!ch1)return;
	if(evFastMode()){ //2026-12-15: 只动真正变色的那一侧
		if(ch0){int o=cellC[0][x][y];cellT[0][x][y][d]=tb;calcBC(1,x,y);evScoreDelta(1,o,-1);evScoreDelta(1,cellC[0][x][y],+1);}
		if(ch1){int o=cellC[1][x][y];cellT[1][x][y][d]=tw;calcBC(2,x,y);evScoreDelta(2,o,-1);evScoreDelta(2,cellC[1][x][y],+1);}
		return;
	}
	CellV old=cellV(x,y);
	cellT[0][x][y][d]=tb;cellT[1][x][y][d]=tw;
	calcBC(1,x,y);calcBC(2,x,y); //best+class 各一遍(原来 4 次 4 方向扫描)
	evApply(x,y,old);
}
//2026-12-15: 落/撤子邻格偏移表(原 4方向x8偏移二重循环, 每节点跑 ~64 次), 预计算去掉乘法与内层分支
static signed char evOffX[32],evOffY[32],evOffW[32],evOffD[32];
static int evOffN=0;
static void initEvOff(){
	if(evOffN)return;
	for(int d=0;d<4;d++)for(int s=-4;s<=4;s++){
		if(!s)continue;
		evOffX[evOffN]=dx[d]*s;evOffY[evOffN]=dy[d]*s;evOffW[evOffN]=(s>0)?(5-s):(4-s);evOffD[evOffN]=d;evOffN++; //2026-12-16: 紧凑码 gPatTbl[59049] 的位权索引
	}
}
//2026-12-16 nbtab: 每格预先算好的界内邻格表(nx,ny,方向,权重), w=0 作结束标记。
//把 evOnPut/evOnUndo 里 32 次循环的 4 次越界比较 + 坐标加法 + gP3Tbl 查表, 换成紧凑表遍历。
struct EvNbEnt{unsigned char x,y,d;unsigned short w;};
static EvNbEnt evNb[25][25][33];
static bool evNbInit=false;
static void initEvNb(){
	if(evNbInit)return;
	evNbInit=true;
	int p3[11];p3[0]=1;for(int i=1;i<11;i++)p3[i]=p3[i-1]*3; //首次 evRebuild 调用时 gP3Tbl 可能还没填
	for(int x=1;x<=N;x++)for(int y=1;y<=N;y++){
		EvNbEnt*p=evNb[x][y];
		for(int i=0;i<evOffN;i++){
			int nx=x+evOffX[i],ny=y+evOffY[i];
			if(nx<1||nx>N||ny<1||ny>N)continue;
			p->x=(unsigned char)nx;p->y=(unsigned char)ny;p->d=(unsigned char)evOffD[i];p->w=(unsigned short)p3[evOffW[i]];
			p++;
		}
		p->x=0;p->y=0;p->d=0;p->w=0;
	}
}
struct EvUndoEnt{unsigned char col,x,y,d,oldT,oldBest,oldC;};
struct EvSnapFrame{
	long long score,hi[3],lo[3],hiCnt[3],fiveCnt[3],link[3],ctr[3];
	unsigned char t0[4],t1[4],b0,b1,c0,c1;
	int undoTop;
};
static EvUndoEnt evEnts[65536];
static EvSnapFrame evSnaps[512];
static int evEntTop=0,evSnapTop=0;
//全量重建缓存: searchBest 开头调用一次(每步一次, ~1800 次 typeDir, 可忽略)
void evRebuild(){
	initSC();
	initBCTbl();
	initEvOff();
	initEvNb(); //2026-12-16 nbtab
	if(!tInit)initTable();
	evScore=0;
	initComb();
	cmbA[1]=cmbA[2]=cmbB[1]=cmbB[2]=0;
	for(int x=1;x<=N;x++)for(int y=1;y<=N;y++)for(int c=0;c<2;c++)for(int d=0;d<4;d++)cellT[c][x][y][d]=T_NONE;
	evHi[1]=evLo[1]=evHi[2]=evLo[2]=0;
	evHiCnt[1]=evHiCnt[2]=0;
	//成五点计数起点: cellBest 必须先全部归 T_NONE, 否则 calcBC 会按旧值误减
	for(int x=0;x<2;x++)for(int y=0;y<25;y++)for(int z=0;z<25;z++)cellBest[x][y][z]=T_NONE;
	evFiveCnt[1]=evFiveCnt[2]=0;
	rebuildShape();
	patRebuildAll(); //全盘模式码重建(每步一次): 之后落子只要对 40 个邻格做加法
	for(int x=1;x<=N;x++)for(int y=1;y<=N;y++){
		if(bd[x][y]){
			cellC[0][x][y]=EC_N;cellC[1][x][y]=EC_N;
			cellBest[0][x][y]=T_NONE;cellBest[1][x][y]=T_NONE;
			continue;
		}
		cellC[0][x][y]=EC_N;cellC[1][x][y]=EC_N; //先清零:evRefreshCell 修正总和时旧类别必须是"净贡献0"
		evRefreshCell(x,y);
	}
	segRebuild();
	evEntTop=0;evSnapTop=0; //快照栈在每步重建时应为空(安全复位)
	evValid=true;
}
bool evReady(){return evValid;}
void evInvalidate(){evValid=false;segValid=false;}
//落子后调用(bd[x][y] 已写入)。被占格退出统计, 周围 4 线 8 邻居x4 格重算。
//vcf/vct/wbook 直接改 bd 但不调这里: 它们都在 searchBest 的 evRebuild 之后
//且"放-收"严格配对、不读缓存, 所以缓存仍然有效。
//2026-12-16: 落子快照撤销。evOnPut 在快速路径下把被改动的邻格旧缓存与全部总和压栈,
//evOnUndo 弹栈直接还原(只需 gCode 反向加减), 省掉撤销时 ~32x2 次模式查表和 calcBC。
static inline void evPushEnt(int col,int x,int y,int d){
	EvUndoEnt &e=evEnts[evEntTop++];
	e.col=(unsigned char)col;e.x=(unsigned char)x;e.y=(unsigned char)y;e.d=(unsigned char)d;
	e.oldT=cellT[col][x][y][d];e.oldBest=cellBest[col][x][y];e.oldC=cellC[col][x][y];
}
//快速路径专用(evFastMode 为真): 与 evRefreshDir 的快速分支逐项相同, 仅改动前记旧值
static inline void evRefreshDirSnap(int x,int y,int d){
	int tb=typeDirCached(x,y,d,1),tw=typeDirCached(x,y,d,2);
	int ch0=cellT[0][x][y][d]!=tb,ch1=cellT[1][x][y][d]!=tw;
	if(!ch0&&!ch1)return;
	if(ch0){
		evPushEnt(0,x,y,d);
		int o=cellC[0][x][y];
		cellT[0][x][y][d]=tb;calcBC(1,x,y);
		int nc=cellC[0][x][y];
		if(nc!=o){evScoreDelta(1,o,-1);evScoreDelta(1,nc,+1);}
	}
	if(ch1){
		evPushEnt(1,x,y,d);
		int o=cellC[1][x][y];
		cellT[1][x][y][d]=tw;calcBC(2,x,y);
		int nc=cellC[1][x][y];
		if(nc!=o){evScoreDelta(2,o,-1);evScoreDelta(2,nc,+1);}
	}
}
void evOnPut(int x,int y){
	if(!evValid)return; //容错: 缓存无效时反正会走 evRebuild 全量兜底
	bool snap=evFastMode();
	EvSnapFrame *fp=0;
	if(snap){
		fp=&evSnaps[evSnapTop++];
		fp->score=evScore;
		for(int i=1;i<=2;i++){
			fp->hi[i]=evHi[i];fp->lo[i]=evLo[i];fp->hiCnt[i]=evHiCnt[i];
			fp->fiveCnt[i]=evFiveCnt[i];fp->link[i]=evLink[i];fp->ctr[i]=evCtr[i];
		}
		memcpy(fp->t0,cellT[0][x][y],4);memcpy(fp->t1,cellT[1][x][y],4);
		fp->b0=cellBest[0][x][y];fp->b1=cellBest[1][x][y];
		fp->c0=cellC[0][x][y];fp->c1=cellC[1][x][y];
		fp->undoTop=evEntTop;
	}
	segTouch(x,y);
	int c=bd[x][y];
	CellV o;
	if(snap){
		int k0=cellC[0][x][y],k1=cellC[1][x][y];
		long long v0=(k0<EC_N)?gW[k0]:0,v1=(k1<EC_N)?gW[k1]:0;
		long long h0=(k0<=EC_O3)?v0:0,l0=(k0<=EC_O3)?0:v0;
		long long h1=(k1<=EC_O3)?v1:0,l1=(k1<=EC_O3)?0:v1;
		evScore-=(h0+l0)-(h1+l1);
		evHi[1]-=h0;evLo[1]-=l0;evHi[2]-=h1;evLo[2]-=l1;
		evHiCnt[1]-=(k0<=EC_43&&v0>0?1:0);evHiCnt[2]-=(k1<=EC_43&&v1>0?1:0);
	}else{
		o=cellV(x,y);
		evScore-=(o.hi[1]+o.lo[1])-(o.hi[2]+o.lo[2]);
		evHi[1]-=o.hi[1];evLo[1]-=o.lo[1];evHi[2]-=o.hi[2];evLo[2]-=o.lo[2];
		evHiCnt[1]-=o.nh[1];evHiCnt[2]-=o.nh[2];
	}
	if(!snap&&needComb())for(int c=1;c<=2;c++){cmbA[c]-=o.ca[c];cmbB[c]-=o.cb[c];} //被占格子退出统计
	cellC[0][x][y]=EC_N;cellC[1][x][y]=EC_N;cellPC[0][x][y]=0;cellPC[1][x][y]=0;
	if(cellBest[0][x][y]==T_FIVE)evFiveCnt[1]--; //被占格退出成五点统计(与 evOnUndo 镜像)
	if(cellBest[1][x][y]==T_FIVE)evFiveCnt[2]--;
	cellBest[0][x][y]=T_NONE;cellBest[1][x][y]=T_NONE;
	for(int d=0;d<4;d++){cellT[0][x][y][d]=T_NONE;cellT[1][x][y][d]=T_NONE;}
	if(c<1||c>2)return;
	evLink[c]+=linkAt(x,y,c);evCtr[c]+=ctrAt(x,y);
	//2026-12-15: 合并 patShift 与刷新循环(同一趟 32 格, 省一次遍历/边界判定; 每格先增码再刷新, 与原顺序等价)
	//2026-12-15: 邻格偏移表化(保持 d 分组顺序)
	if(snap){
		for(const EvNbEnt*p=evNb[x][y];p->w;p++){
			int nx=p->x,ny=p->y;
			if(bd[nx][ny])continue;
			int w=p->w;
			int d=p->d;
			gCode[c-1][nx][ny][d]+=w;
			gCode[2-c][nx][ny][d]+=2*w;
			evRefreshDirSnap(nx,ny,d);
		}
	}else{
		for(const EvNbEnt*p=evNb[x][y];p->w;p++){
			int nx=p->x,ny=p->y;
			if(bd[nx][ny])continue;
			int w=p->w;
			int d=p->d;
			gCode[c-1][nx][ny][d]+=w;
			gCode[2-c][nx][ny][d]+=2*w;
			evRefreshDir(nx,ny,d);
		}
	}
	if(nnueOn())nnueUpdate(x,y,bd[x][y],1); //NNUE 累加器与棋盘同步(落子后 x,y 已写入)
}
//撤子后调用(bd[x][y] 已清零)。与 evOnPut 镜像: 该格重新入统计, 邻居重算。
void evOnUndo(int x,int y,int c){
	if(!evValid)return;
	if(evFastMode()){ //2026-12-16: 快照还原(与 evOnPut 的 snap 帧严格 LIFO 对应)
		EvSnapFrame &f=evSnaps[--evSnapTop];
		for(const EvNbEnt*p=evNb[x][y];p->w;p++){
			int nx=p->x,ny=p->y;
			if(bd[nx][ny])continue;
			int w=p->w;
			int d=p->d;
			gCode[c-1][nx][ny][d]-=w;
			gCode[2-c][nx][ny][d]-=2*w;
		}
		while(evEntTop>f.undoTop){
			EvUndoEnt &e=evEnts[--evEntTop];
			cellT[e.col][e.x][e.y][e.d]=e.oldT;
			cellBest[e.col][e.x][e.y]=e.oldBest;
			cellC[e.col][e.x][e.y]=e.oldC;
		}
		memcpy(cellT[0][x][y],f.t0,4);memcpy(cellT[1][x][y],f.t1,4);
		cellBest[0][x][y]=f.b0;cellBest[1][x][y]=f.b1;
		cellC[0][x][y]=f.c0;cellC[1][x][y]=f.c1;
		evScore=f.score;
		for(int i=1;i<=2;i++){
			evHi[i]=f.hi[i];evLo[i]=f.lo[i];evHiCnt[i]=f.hiCnt[i];
			evFiveCnt[i]=f.fiveCnt[i];evLink[i]=f.link[i];evCtr[i]=f.ctr[i];
		}
		if(nnueOn())nnueUpdate(x,y,c,0);
		return;
	}
	segTouch(x,y);
	evLink[c]-=linkAt(x,y,c);evCtr[c]-=ctrAt(x,y);
	//2026-12-15: 合并 patShift(-1) 与刷新循环(等价于原两步)
	for(const EvNbEnt*p=evNb[x][y];p->w;p++){
		int nx=p->x,ny=p->y;
		if(bd[nx][ny])continue;
		int w=p->w;
		int d=p->d;
		gCode[c-1][nx][ny][d]-=w;
		gCode[2-c][nx][ny][d]-=2*w;
		evRefreshDir(nx,ny,d);
	}
	//2026-12-15 试验: 该格码在占期间从未被改(patShift 跳过 s=0 与所有被占格), 腾空后即为原值, 不重建
	evRefreshCell(x,y); //该格重新变空(old 类别是 EC_N, 净贡献 0)
	if(nnueOn())nnueUpdate(x,y,c,0);
}
//2026-12-02: VCT 专用【轻量】增量更新。VCT 只读 cellBest / cellT / evFiveCnt / 码表(gPatTbl),
//不读评估总分与棋型类别, 所以整趟维护可以省掉 evScore / evHi / evLo / evHiCnt / cmbA / cmbB /
//evLink / evCtr / segment / cellC / cellPC。
//正确性前提: 必须严格 put/undo 成对。期间这些字段保持"未落子"的原值(既没被写脏也没被漏写),
//所以 VCT 返回后评估缓存与真实棋盘仍然逐字一致 —— 等价于这些子从没落过。
static inline void calcBest(int c,int x,int y){
	const unsigned char*t=cellT[c-1][x][y];
	int best=T_NONE;
	for(int d=0;d<4;d++){int v=t[d];if(v<best)best=v;}
	unsigned char&cb=cellBest[c-1][x][y];
	if(cb==T_FIVE)evFiveCnt[c]--;
	cb=best;
	if(best==T_FIVE)evFiveCnt[c]++;
}
static inline void evRefreshDirLite(int x,int y,int d){
	int tb=typeDirCached(x,y,d,1),tw=typeDirCached(x,y,d,2);
	if(cellT[0][x][y][d]==tb&&cellT[1][x][y][d]==tw)return;
	cellT[0][x][y][d]=tb;cellT[1][x][y][d]=tw;
	calcBest(1,x,y);calcBest(2,x,y);
}
static inline void evRefreshCellLite(int x,int y){
	for(int c=1;c<=2;c++){
		for(int d=0;d<4;d++)cellT[c-1][x][y][d]=typeDirCached(x,y,d,c);
		calcBest(c,x,y);
	}
}
void evOnPutLite(int x,int y){
	if(!evValid)return;
	int c=bd[x][y];
	if(cellBest[0][x][y]==T_FIVE)evFiveCnt[1]--;
	if(cellBest[1][x][y]==T_FIVE)evFiveCnt[2]--;
	cellBest[0][x][y]=T_NONE;cellBest[1][x][y]=T_NONE;
	for(int d=0;d<4;d++){cellT[0][x][y][d]=T_NONE;cellT[1][x][y][d]=T_NONE;}
	if(c<1||c>2)return;
	patShift(x,y,c,+1);
	for(const EvNbEnt*p=evNb[x][y];p->w;p++){
		int nx=p->x,ny=p->y;
		if(bd[nx][ny])continue;
		evRefreshDirLite(nx,ny,p->d);
	}
	if(nnueOn())nnueUpdate(x,y,bd[x][y],1);
}
void evOnUndoLite(int x,int y,int c){
	if(!evValid)return;
	patShift(x,y,c,-1);
	for(const EvNbEnt*p=evNb[x][y];p->w;p++){
		int nx=p->x,ny=p->y;
		if(bd[nx][ny])continue;
		evRefreshDirLite(nx,ny,p->d);
	}
	evRefreshCellLite(x,y);
	if(nnueOn())nnueUpdate(x,y,c,0);
}
//自检: 缓存与"全盘重算"逐格比对 + 总和比对。EVCHK=1 时 searchBest 末尾调用。
bool evSelfCheck(){
	if(!evValid)return true;
	if(!segSelfCheck()){fprintf(stderr,"[EVCHK] seg cache mismatch\n");return false;}
	long long sum=0;bool ok=true;int bad=0;
	long long a1=0,a2=0,b1=0,b2=0;
	for(int x=1;x<=N;x++)for(int y=1;y<=N;y++){
		if(bd[x][y])continue;
		for(int c=1;c<=2;c++){
			int id=combIdx(cellT[c-1][x][y][0],cellT[c-1][x][y][1],cellT[c-1][x][y][2],cellT[c-1][x][y][3]);
			long long va=gComb[0][id],vb=gComb[1][id];
			if(c==1){a1+=va;b1+=vb;}else{a2+=va;b2+=vb;}
		}
	}
	if(a1!=cmbA[1]||a2!=cmbA[2]||b1!=cmbB[1]||b2!=cmbB[2]){
		fprintf(stderr,"[EVCHK] comb cache mismatch\n");ok=false;
	}
	for(int x=1;x<=N;x++)for(int y=1;y<=N;y++){
		if(bd[x][y])continue;
		int cb=classifyPoint(x,y,1),cw=classifyPoint(x,y,2);
		if(cb!=cellC[0][x][y]||cw!=cellC[1][x][y]){
			if(bad<5)fprintf(stderr,"[EVCHK] (%d,%d) cache B/W=%d/%d full=%d/%d\n",
				x,y,cellC[0][x][y],cellC[1][x][y],cb,cw);
			bad++;ok=false;
		}
		long long net=(!gTableMode)
			? (long long)(cb<EC_N?gW[cb]:0)-(cw<EC_N?gW[cw]:0)
			: (long long)gT[cb][cw]-gT[cw][cb];
		sum+=net;
	}
	if(sum!=evScore){
		fprintf(stderr,"[EVCHK] sum mismatch: inc=%lld full=%lld\n",evScore,sum);
		ok=false;
	}
	for(int c=1;c<=2;c++){ //成五点计数自检
		int cnt=0;
		for(int x=1;x<=N;x++)for(int y=1;y<=N;y++)
			if(!bd[x][y]&&cellBest[c-1][x][y]==T_FIVE)cnt++;
		if(cnt!=evFiveCnt[c]){
			fprintf(stderr,"[EVCHK] five cnt mismatch c=%d inc=%d full=%d\n",c,evFiveCnt[c],cnt);
			ok=false;
		}
	}
	return ok;
}
//2026-12-16: 快速路径缓存全量自检(EVFASTCHK=1): 保存当前缓存 -> evRebuild 从棋盘重算 -> 逐字节比对
bool evFastCheck(){
	if(!evValid)return true;
	static unsigned char st[2][25][25][4],sb[2][25][25],sc[2][25][25];
	memcpy(st,cellT,sizeof cellT);memcpy(sb,cellBest,sizeof cellBest);memcpy(sc,cellC,sizeof cellC);
	long long ss=evScore;
	long long sh[3],sl[3],sn[3],sf[3],sk[3],sr[3];
	for(int i=0;i<3;i++){sh[i]=evHi[i];sl[i]=evLo[i];sn[i]=evHiCnt[i];sf[i]=evFiveCnt[i];sk[i]=evLink[i];sr[i]=evCtr[i];}
	evRebuild();
	bool ok=true;
	if(memcmp(st,cellT,sizeof cellT)!=0){fprintf(stderr,"[EVFASTCHK] cellT mismatch\n");ok=false;}
	if(memcmp(sb,cellBest,sizeof cellBest)!=0){fprintf(stderr,"[EVFASTCHK] cellBest mismatch\n");ok=false;}
	if(memcmp(sc,cellC,sizeof cellC)!=0){fprintf(stderr,"[EVFASTCHK] cellC mismatch\n");ok=false;}
	if(ss!=evScore){fprintf(stderr,"[EVFASTCHK] score %lld vs %lld\n",ss,evScore);ok=false;}
	for(int i=0;i<3;i++){
		if(sh[i]!=evHi[i]||sl[i]!=evLo[i]||sn[i]!=evHiCnt[i]||sf[i]!=evFiveCnt[i]||sk[i]!=evLink[i]||sr[i]!=evCtr[i]){
			fprintf(stderr,"[EVFASTCHK] sums mismatch idx=%d\n",i);ok=false;
		}
	}
	return ok;
}
//---- 读缓存的快速版威胁扫描(供 search 使用; vcf/vct 仍用 threat.cpp 原版) ----
//语义与 vcf.cpp 的 winPoint 相同(返回扫描序第一个成五点), 但 O(1) 查表
int winPointCache(int c){
	for(int x=1;x<=N;x++)for(int y=1;y<=N;y++)
		if(!bd[x][y]&&cellBest[c-1][x][y]==T_FIVE)return x*100+y;
	return 0;
}
//2026-12-02: VCT 用的"立即胜"判定(成五/活四/双冲四)。
//判定集合与 vct.cpp 原 attImmediateWin 逐项相同(五点 O(1) -> 活四 -> 双冲四),
//但不再分配临时 vector、不再 sort, 也不再额外扫一遍赢点: 把"成五"并进同一趟扫描。
//威胁点必然贴近已有子(成四要在 5 格内凑 3 子), 扫包围框+4 与全盘等价。
int evImmediateWin(int c){
	if(evFiveCnt[c]>0)return winPointCache(c);
	//全盘 1..N: VCT 内部直接改 bd 不刷新包围框, 用 scanRange 会漏掉框外的威胁点
	for(int x=1;x<=N;x++)for(int y=1;y<=N;y++){
		if(bd[x][y])continue;
		int t=cellBest[c-1][x][y];
		if(t<=T_O4)return x*100+y;
		if(t==T_F4&&doubleType(x,y,c)==2)return x*100+y;
	}
	return 0;
}
//2026-11-25: 一次遍历同时判断双方是否有成五点。静搜每节点原本要独立扫两遍全盘
//(判己方 + 判对方), 合并成一遍; 两边都找到就提前退出。
//返回 bit0=my 有成五点, bit1=opp 有成五点。
int evFivePointBoth(int my,int opp){
	int r=0;
	if(evFiveCnt[my]>0)r|=1;   //O(1): 计数在 calcBC 里增量维护
	if(evFiveCnt[opp]>0)r|=2;
	return r;
}
//2026-12-16 simdscan: 不变量——已占格的 cellBest 恒为 T_NONE(6), 所以判 "<=minT(<=T_O2)"
//不再需要读 bd。用 SSE2 一次比较一行 15 个字节, 只对命中位 push, 顺序与原全盘扫描一致(x,y 升序)。
static inline void scanThrSIMD(int c,int minT,vector<pair<int,int> >&v){
	__m128i lim=_mm_set1_epi8((char)(minT+1)); // lim > d  <=> d <= minT (d 取值 0..6, 有符号比较安全)
	for(int x=1;x<=N;x++){
		const unsigned char* row=&cellBest[c-1][x][0]; // row[1..N] 是本行候选
		__m128i d=_mm_loadu_si128((const __m128i*)(row+1)); // 读 row[1..16], 行宽 25 合法
		int mask=_mm_movemask_epi8(_mm_cmpgt_epi8(lim,d))&0x7FFF; // 只要 y=1..15
		while(mask){
			int bit=__builtin_ctz(mask);mask&=mask-1;
			int y=bit+1;
			v.push_back(make_pair((int)row[y],x*100+y));
		}
	}
}
//语义与 threat.cpp 的 genThreats 完全相同(威胁点必然在棋子4格内, 全盘扫描等价)
void genThreatsCache(int c,int minType,vector<pair<int,int> >&v){
	v.clear();
	if(minType<=T_O2){scanThrSIMD(c,minType,v);sort(v.begin(),v.end());return;}
	for(int x=1;x<=N;x++)for(int y=1;y<=N;y++){
		if(bd[x][y])continue;
		int t=cellBest[c-1][x][y];
		if(t<=minType)v.push_back(make_pair(t,x*100+y));
	}
	sort(v.begin(),v.end());
}
//2026-11-25: 一次遍历同时收集"己方 >=minT1"和"对方 >=minT2"的威胁点。
//2026-12-16 simdscan: 静搜/主搜索热路径改走 SSE2 行比较, 不再逐格读 bd 与两次查表分支。
//2026-12-16 pairsort: 本函数两个调用方(addThreatMoves/genQ)随后都会对合并结果整体 sort,
// 且去重只依赖集合不依赖顺序(己方表先入, 同点保留己方表项), 所以这里不再对 v1/v2 各自排序。
// genThreatsCache 仍保留排序(其调用方 vct.cpp 依赖"已按威胁等级降序")。
void genThreatsPairCache(int pl,int minT1,int minT2,
		std::vector<std::pair<int,int> >&v1,std::vector<std::pair<int,int> >&v2){
	v1.clear();v2.clear();
	if(minT1<=T_O2&&minT2<=T_O2){
		scanThrSIMD(pl,minT1,v1);
		scanThrSIMD(3-pl,minT2,v2);
		return;
	}
	for(int x=1;x<=N;x++)for(int y=1;y<=N;y++){
		if(bd[x][y])continue;
		int m=x*100+y;
		int b1=cellBest[pl-1][x][y];
		int b2=cellBest[2-pl][x][y];
		if(b1<=minT1)v1.push_back(make_pair(b1,m));
		if(b2<=minT2)v2.push_back(make_pair(b2,m));
	}
}
//c 有多少个成五点(替换已删除的 twoFive 全盘扫描)
int evFivePointCount(int c){
	return evFiveCnt[c]; //O(1), 语义同原全盘扫描(只数空格)
}
//c 是否存在 <=minType 的威胁点(替换已删除的 hasFour 全盘扫描)
bool evHasThreat(int c,int minType){
	if(minType<=T_O2){
		__m128i lim=_mm_set1_epi8((char)(minType+1));
		for(int x=1;x<=N;x++){
			const unsigned char* row=&cellBest[c-1][x][0];
			__m128i d=_mm_loadu_si128((const __m128i*)(row+1));
			if(_mm_movemask_epi8(_mm_cmpgt_epi8(lim,d))&0x7FFF)return true;
		}
		return false;
	}
	for(int x=1;x<=N;x++)for(int y=1;y<=N;y++)
		if(!bd[x][y]&&cellBest[c-1][x][y]<=minType)return true;
	return false;
}

int pointVal(int x,int y,int c){
	initSC();
	if(evValid&&!bd[x][y]){ //缓存路径: O(1) 查表
		int k=cellC[c-1][x][y];
		return k<EC_N?gW[k]:0;
	}
	int k=classifyPoint(x,y,c);
	return k<EC_N?gW[k]:0;
}

//2026-11-25: 该空点是否我方"双威胁"(双三/四三/双四)。O(1) 查增量缓存。
//走子生成原先用 pointVal>=SC_D3 判断, 但 SC_D3 与 gW 量纲不匹配恒假, 分支从未生效;
//改为直接判类别, 与权重数值无关。
bool evIsDoubleThreat(int x,int y,int c){
	initSC();
	int k;
	if(evValid&&!bd[x][y])k=cellC[c-1][x][y];
	else k=classifyPoint(x,y,c);
	return k==EC_D3||k==EC_43||k==EC_D4;
}
static bool hasNear(int x,int y){ //该空点附近有子吗
	for(int d=0;d<4;d++)for(int s=-1;s<=1;s+=2){
		int nx=x+dx[d]*s,ny=y+dy[d]*s;
		if(nx>=1&&nx<=N&&ny>=1&&ny<=N&&bd[nx][ny])return 1;
	}
	return 0;
}
int evalSide(int c){
	initSC();
	if(!tInit)initTable();
	long long s=0;
	int x0,x1,y0,y1;scanRange(x0,x1,y0,y1,2);
	if(!gTableMode){
		//快速路径: 退化表(gT[i][j]=gW[i])时只算我方棋型, 与重构前完全一致
		for(int x=x0;x<=x1;x++)for(int y=y0;y<=y1;y++){
			if(bd[x][y]||!hasNear(x,y))continue;
			int k=classifyPoint(x,y,c);
			if(k<EC_N)s+=gW[k];
		}
		return (int)s;
	}
	//二维表路径: 每格要查双方类别(约慢一倍), 只在标定高级权重时使用
	int o=3-c;
	for(int x=x0;x<=x1;x++)for(int y=y0;y<=y1;y++){
		if(bd[x][y]||!hasNear(x,y))continue;
		s+=gT[classifyPoint(x,y,c)][classifyPoint(x,y,o)];
	}
	return (int)s;
}
//2026-11-25: 本函数只被工具/标定使用(diag_*, test_eval)。搜索走 evalStm(增量路径),
//不看 EVALINC —— 所以"EVALINC=0 回退旧全量路径"只对本函数成立, 对棋力零影响。
int evaluate(int ply){
	initSC();
	if(!tInit)initTable();
	(void)ply;
	int s;
	if(incMode()){
		//增量路径: O(1) 读运行总和。缓存无效(开局/工具直接调用)时自动重建。
		//注意: 与旧路径唯一的语义差别是这里统计全盘空格(旧路径只扫 bbox+2),
		//bbox 外 3~4 格处的棋型也被计入, 语义上更完整且与 bbox 无关(TT 更稳)。
		if(!evValid)evRebuild();
		s=(int)evScore;
	}else{
		int b=evalSide(1),w=evalSide(2);
		s=b-w; //严格对称:同一函数算黑白,值差=局势
	}
	if(s>400000)s=400000;
	else if(s<-400000)s=-400000;
	return s; //黑方视角
}

//(x,y) 是否为 c 的成五点(增量缓存 O(1) 查询, staged movegen 用)
int pointTypeCache(int x,int y,int c){
	//缓存无效时退回原始计算(测试/工具可能在 evRebuild 之前调用)
	if(!evValid)return pointType(x,y,c); //缓存未建时退回原始计算
	return cellBest[c-1][x][y];
}
bool evFivePointAt(int c,int x,int y){
	return !bd[x][y]&&cellBest[c-1][x][y]==T_FIVE;
}

//2026-11-04:当前行棋方视角评估(negamax),默认参数下与 evaluate()+视角翻转严格等价
//攻:my全部潜力*ATK;守:opp硬威胁满分、opp软潜力*DEF;硬防守永不打折=>进攻模式不会漏必应手
//tempo:我方高阶逼迫点数(抢先手/保持压迫),早期权重更高,对应#7的side-to-move结论
//link/center:连接度与中心空间,治"落子稀松/下在无子力一侧"
//2026-12-10: 手工评估本体(原 evalStm 全部内容)，抽出以便与 NNUE 按比例混合
static int evalHand(int stm,int ply){
	initSC();initCfg();
	if(!tInit)initTable();
	if(!evValid)evRebuild();
	if(fullMode()){
		initComb();
		int o=3-stm;
		long long s=(cmbA[stm]+segScore[stm])-(cmbB[o]+segScore[o]);
		if(s>400000)s=400000;else if(s<-400000)s=-400000;
		return (int)s;
	}
	if(segMode()){
		static int gSegScale=[](){const char*e=getenv("SEGSCALE");int v=e?atoi(e):1;return v<1?1:v;}();
		long long s=(segScore[stm]-segScore[3-stm])*gSegScale;
		long long cap=400000LL*gSegScale;
		if(s>cap)s=cap;else if(s<-cap)s=-cap;
		return (int)s;
	}
	int o=3-stm;
	long long s=(evHi[stm]+evLo[stm])*gAtk/1000
		-(evHi[o]*1000+evLo[o]*gDef)/1000;
	if(gTempo){
		long long t=(long long)gTempo*(evHiCnt[stm]*2-evHiCnt[o]);
		if(ply<20)t=t*(120-ply*3)/100;
		s+=t;
	}
	if(gLink)s+=(long long)gLink*(evLink[stm]-evLink[o]);
	if(gCenter)s+=(long long)gCenter*(evCtr[stm]-evCtr[o]);
	if(s>400000)s=400000;
	else if(s<-400000)s=-400000;
	return (int)s;
}

int evalStm(int stm,int ply){
	static int gBlend=[](){const char*e=getenv("NNUEBLEND");int v=e?atoi(e):100;if(v<0)v=0;if(v>100)v=100;return v;}(); //NNUE 占比% (默认100=纯NNUE, 0=纯手工)
	bool nn=(nnueOn()&&nnueReady());
	if(nn&&gBlend>=100)return nnueEvalAcc(stm);
	int h=evalHand(stm,ply);
	if(nn&&gBlend>0)return (int)(((long long)h*(100-gBlend)+(long long)nnueEvalAcc(stm)*gBlend)/100);
	return h;
}
