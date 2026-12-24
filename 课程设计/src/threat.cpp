#include<bits/stdc++.h>
using namespace std;
#include"threat.h"
RunInfo runAt(int x,int y,int d,int c){
	RunInfo r;r.len=1;r.op=0;
	for(int s=-1;s<=1;s+=2){
		int cnt=0,nx=x+dx[d]*s,ny=y+dy[d]*s;
		while(nx>=1&&nx<=N&&ny>=1&&ny<=N&&bd[nx][ny]==c){
			cnt++;nx+=dx[d]*s;ny+=dy[d]*s;
		}
		r.len+=cnt;
		if(nx>=1&&nx<=N&&ny>=1&&ny<=N&&!bd[nx][ny])r.op|=(s<0?1:2);
	}
	return r;
}
int typeDirOld(int x,int y,int d,int c){
	RunInfo r=runAt(x,y,d,c);
	if(r.len>=5)return T_FIVE;
	if(r.len==4)return r.op==3?T_O4:(r.op?T_F4:T_NONE);
	if(r.len==3)return r.op==3?T_O3:(r.op?T_S3:T_NONE);
	if(r.len==2)return r.op==3?T_O2:T_NONE;
	return T_NONE;
}
// ============ 9+2 格窗口棋型表 (2026-10-30, 思路抄自 Rapfi 的 shape 表) ============
// 旧 typeDir 只数"连续棋子", 完全看不见跳棋型——X.XXX(跳四)/XX.X(跳三)/
// X.X.X(双跳)一律按"无棋型"处理, 这是评估信息量天花板的头号来源。新方案:
//   以 (x,y) 为中心取方向 d 上 11 格窗口(±5), 编码成 3^11=177147 个模式码,
//   启动时用"暴力但精确"的递归分类器逐码填表: 模式码 -> 棋型。运行时 O(11) 编码+查表。
//   窗口取 ±5 而不是 ±4 的原因: 跳活三补一子成"活四"后, 活四的两个成五点
//   可以在距离中心 5 的位置(例: _XXXX_ 中间是跳三时), ±4 会把活三错判成眠三。
// 参考分类器定义(对颜色 c, 中心 Q 为空点, 假设 Q 落 c 后):
//   1. 窗口内任一含 Q 的 5 连段全为 c                          -> T_FIVE
//   2. "补一子即成五"的空点(成五点)有 >=2 个(互不相同)          -> T_O4 (对手堵不完, 等价活四)
//      成五点恰 1 个                                          -> T_F4 (冲四, 含跳四)
//   3. 再补一子后出现 T_O4 级结构                               -> T_O3 (活三, 含跳活三)
//      再补一子后出现冲四                                      -> T_S3 (眠三, 含跳眠三)
//   4. 再补两子后出现活四/成五                                 -> T_O2 (活二, 含跳活二)
//   5. 否则                                                    -> T_NONE
// 正确性要点: 含中心的 5 连段全部落在 ±5 窗口内(共 5+2*? 段, 边界用"墙"=对方处理);
// "成五点"所在 5 连段内不允许有墙, 且其余 4 格必须是真棋子。
unsigned char gPatTbl[59049]; //3^10 紧凑码(2026-12-16: 中心格恒空不编码, 原 3^11 有效值只占 1/3 且稀疏分布在 173KB 里)
static bool patInit=false;
static int patCode(int x,int y,int d,int c){
	int idx=0,p3=1;
	for(int k=-5;k<=5;k++){
		if(!k)continue; //2026-12-16: 中心格恒为空不进码(紧凑 3^10)
		int nx=x+dx[d]*k,ny=y+dy[d]*k;
		int v;
		if(nx<1||nx>N||ny<1||ny>N)v=2;        //墙: 视同对方棋子(挡)
		else if(bd[nx][ny]==c)v=1;             //己方棋子
		else if(bd[nx][ny]==0)v=0;             //空
		else v=2;                               //对方棋子
		idx+=v*p3;p3*=3;
	}
	return idx;
}
//分析"Q(中心)已按 c 落子"的窗口: five=是否已成五; comps[]=各成五点位置; nc=成五点个数
//注意: 成五点必须落在"无墙且恰有 1 个空格"的含中心 5 连段里
static void patAnalyze(int*w,int&five,int comps[11],int&nc){
	five=0;nc=0;
	for(int i=0;i<11;i++)comps[i]=0;
	for(int i=1;i<=5;i++){ //含中心(idx5)的 5 连段: 起点 i=1..5
		int cz=0,cw=0,z=-1,allc=1;
		for(int j=i;j<i+5;j++){
			if(w[j]==1)continue;
			if(w[j]==0){cz++;z=j;} else cw++; //w[j]==2 墙/对方
		}
		if(cw==0&&cz==0){five=1;return;}  //全为己方: 成五
		if(cw==0&&cz==1&&!comps[z]){comps[z]=1;nc++;} //恰1空+无墙: 成五点
	}
}
static int patType(int idx){
	static int w[11];
	{int t=idx;w[5]=0;for(int i=0;i<11;i++){if(i==5)continue;w[i]=t%3;t/=3;}} //2026-12-16: 紧凑码跳过中心位
	if(w[5]==2)return T_NONE; //中心被对方占: 无落子价值
	if(w[5]==0)w[5]=1;        //假设中心落 c(己方占着时本就视作已落)
	int five,comps[11],nc;
	patAnalyze(w,five,comps,nc);
	if(five)return T_FIVE;
	if(nc>=2)return T_O4;
	if(nc==1)return T_F4;
	//三阶: 补一子
	bool s3=false;
	int f2,c2[11],n2;
	for(int e=0;e<11;e++){
		if(w[e])continue;
		w[e]=1;
		patAnalyze(w,f2,c2,n2);
		w[e]=0;
		if(n2>=2)return T_O3; //补一子成活四/双成五点 -> 活三(跳活三在此被看见)
		if(n2==1)s3=true;
	}
	if(s3)return T_S3;
	//二阶: 补两子
	int f3,c3[11],n3;
	for(int e1=0;e1<11;e1++){
		if(w[e1])continue;
		w[e1]=1;
		for(int e2=e1+1;e2<11;e2++){
			if(w[e2])continue;
			w[e2]=1;
			patAnalyze(w,f3,c3,n3);
			w[e2]=0;
			if(f3||n3>=2){w[e1]=0;return T_O2;} //补两子成五/活四 -> 活二(含跳活二)
		}
		w[e1]=0;
	}
	return T_NONE;
}
static void initPat(){
	if(patInit)return;
	for(int i=0;i<59049;i++)gPatTbl[i]=(unsigned char)patType(i);
	patInit=true;
}
int typeDir(int x,int y,int d,int c){
	initPat();
	if(bd[x][y])return typeDirOld(x,y,d,c); //被占的点没有"落子价值", 保守走旧逻辑
	return gPatTbl[patCode(x,y,d,c)];
}

// ============ 增量模式码缓存 (2026-10-31) ============
// 背景: gprof 实测 typeDir 占整机 CPU 63.6%(每局 335 万次), 全部来自增量评估的落子维护
//   —— evOnPut/evOnUndo 每步要对 40 个邻格 x 双方各重算一次棋型码, 每次都是 11 次 bd 读取+编码。
// 观察: 棋型码本身是"以 Q 为中心、方向 d 的 11 格三进制数"。落一子 P 到 Q 的第 s 格,
//   只是把 Q 的码加上 v*3^(s+5)(v=1 己方 / 2 对方), 与其它 10 位无关。
//   于是维护 40 个邻格只要 80 次整数加法, 免掉 880 次 bd 读取与全部乘法。
// 正确性不变量: 允许"改 bd 但不通知"的代码必须放-收严格配对(vct/wbook 就是),
//   此时码缓存与棋面仍然一致; 任何进入搜索的落子都必须走 evOnPut/evOnUndo。
unsigned short gCode[2][25][25][4];  //gCode[c-1][x][y][d]: 空点 (x,y) 方向 d 对颜色 c 的模式码 (2026-11-25: 去 static)
int gP3Tbl[11]; //2026-12-15: 去 static, 供 eval.cpp 合并循环用
static bool codeOn=false;
static void patCell(int x,int y){
	for(int c=1;c<=2;c++)for(int d=0;d<4;d++)gCode[c-1][x][y][d]=patCode(x,y,d,c);
}
void patRebuildAll(){ //全盘重建(每步一次, ~2 万次 bd 读取, 可忽略)
	initPat();
	gP3Tbl[0]=1;for(int i=1;i<11;i++)gP3Tbl[i]=gP3Tbl[i-1]*3;
	for(int x=1;x<=N;x++)for(int y=1;y<=N;y++)if(!bd[x][y])patCell(x,y);
	codeOn=true;
}
void patRebuildCell(int x,int y){ //单格重建: 该格刚从"被占"变回"空", 中心位不再可信
	if(!codeOn||bd[x][y])return;
	patCell(x,y);
}
struct PatNb{unsigned char x,y,d;unsigned short w;};
static PatNb gPatNb[25][25][33];
static bool gPatNbInited=false;
static void initPatNb(){
	if(gPatNbInited)return;
	gPatNbInited=true;
	int p3[11];p3[0]=1;for(int i=1;i<11;i++)p3[i]=p3[i-1]*3;
	for(int x=1;x<=N;x++)for(int y=1;y<=N;y++){
		PatNb*q=gPatNb[x][y];
		for(int d=0;d<4;d++)for(int s=-4;s<=4;s++){
			if(!s)continue;
			int nx=x+dx[d]*s,ny=y+dy[d]*s;
			if(nx<1||nx>N||ny<1||ny>N)continue;
			q->x=(unsigned char)nx;q->y=(unsigned char)ny;q->d=(unsigned char)d;
			q->w=(unsigned short)(s>0?p3[5-s]:p3[4-s]);
			q++;
		}
		q->x=0;q->y=0;q->d=0;q->w=0;
	}
}
void patShift(int x,int y,int c,int sign){
	if(!codeOn)return;
	initPatNb();
	int s1=sign,s2=sign*2;
	for(const PatNb*q=gPatNb[x][y];q->w;q++){
		if(bd[q->x][q->y])continue;
		int w=(int)q->w;
		gCode[c-1][q->x][q->y][q->d]+=s1*w;
		gCode[2-c][q->x][q->y][q->d]+=s2*w;
	}
}
//2026-11-25: typeDirCached 已移到 threat.h 做 inline(每节点约 80 次调用, 跨 TU 无法内联)
int pointType(int x,int y,int c){
	int t=T_NONE;
	for(int d=0;d<4;d++)t=min(t,typeDir(x,y,d,c));
	return t;
}
int doubleType(int x,int y,int c){
	int o3=0,f4=0;
	for(int d=0;d<4;d++){
		int t=typeDir(x,y,d,c);
		if(t==T_O3)o3++;
		if(t==T_O4||t==T_F4)f4++;
	}
	if(f4>=2)return 2;
	if(o3>=2)return 1;
	return 0;
}
//(x,y)八邻域是否有子:任何"落子后成三/成四/成五"的点必然紧贴己方某子
//(连珠是连续的,落子在空点要连成3连以上,至少有一个相邻子),故可作廉价前置剪枝
bool nearStone(int x,int y){
	for(int d=0;d<4;d++)for(int s=-1;s<=1;s+=2){
		int nx=x+dx[d]*s,ny=y+dy[d]*s;
		if(nx>=1&&nx<=N&&ny>=1&&ny<=N&&bd[nx][ny])return 1;
	}
	return 0;
}
void genThreats(int c,int minType,vector<pair<int,int> >&v){
	v.clear();
	int x0,x1,y0,y1;scanRange(x0,x1,y0,y1,4); //只扫棋子框+4:威胁点必然贴近已有子
	for(int x=x0;x<=x1;x++)for(int y=y0;y<=y1;y++){
		if(bd[x][y]||!nearStone(x,y))continue; //远点不可能成威胁,跳过省掉pointType开销
		int t=pointType(x,y,c);
		if(t<=minType)v.push_back(make_pair(t,x*100+y));
	}
	sort(v.begin(),v.end());
}
