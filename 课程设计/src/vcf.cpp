#include<bits/stdc++.h>
using namespace std;
#include"threat.h"
#include"eval.h"  //VCF走增量缓存: winPointCache/pointTypeCache/evOnPut
#include"vcf.h"
#include"nnue.h"  //2026-12-19: VCF 期间暂停 NNUE 累加器更新
long long vcfNodes=0;
const int VCF_MAXD=20; //攻击方最多手数
long long vcfNodeCap=400000; //VCF节点上限(可调): 根层攻击检测用默认; 搜索内防守探测用很小值换速度
int firstMv;
bool (*vcfAbortHook)()=0;
int vcfTimeLimit=0;
chrono::steady_clock::time_point vcfT0;
static bool vcfStop(){ //节点计数低频采样:每2048节点才判一次时钟/外部预算
	if(vcfTimeLimit&&chrono::duration_cast<chrono::milliseconds>(chrono::steady_clock::now()-vcfT0).count()>vcfTimeLimit)return 1;
	if(vcfAbortHook&&vcfAbortHook())return 1;
	return 0;
}
int winPoint(int c){ //c的成五点,没有返回0
	//缓存可用时走 O(225) 整数比较(原始实现是 225x4 次 typeDir, 相差约 50 倍)
	if(evReady())return winPointCache(c);
	int x0,x1,y0,y1;scanRange(x0,x1,y0,y1,4);
	for(int x=x0;x<=x1;x++)for(int y=y0;y<=y1;y++)
		if(!bd[x][y]&&nearStone(x,y)&&pointType(x,y,c)==T_FIVE)return x*100+y;
	return 0;
}
void genNear(int c,int minType,vector<pair<int,int> >&v){ //只搜有子的邻域,剪掉荒州
	v.clear();
	int x0,x1,y0,y1;scanRange(x0,x1,y0,y1,4);
	for(int x=x0;x<=x1;x++)for(int y=y0;y<=y1;y++){
		if(bd[x][y])continue;
		int near=0;
		for(int d=0;d<4&&!near;d++)for(int s=-1;s<=1&&!near;s+=2){
			int nx=x+dx[d]*s,ny=y+dy[d]*s;
			if(nx>=1&&nx<=N&&ny>=1&&ny<=N&&bd[nx][ny])near=1;
		}
		if(!near)continue;
		int t=pointTypeCache(x,y,c); //缓存版: O(1)查表(原始 typeDir 要扫11格)
		if(t<=minType)v.push_back(make_pair(t,x*100+y));
	}
	sort(v.begin(),v.end());
}
int blockPoint(int m,int c){ //m点(已落c)冲四的唯一堵点;活四返回-1;死四返回0
	int x=m/100,y=m%100;
	for(int d=0;d<4;d++){
		int cn=0,cp=0;
		for(int s=1;;s++){int nx=x-dx[d]*s,ny=y-dy[d]*s;if(nx<1||nx>N||ny<1||ny>N||bd[nx][ny]!=c)break;cn++;}
		for(int s=1;;s++){int nx=x+dx[d]*s,ny=y+dy[d]*s;if(nx<1||nx>N||ny<1||ny>N||bd[nx][ny]!=c)break;cp++;}
		if(cn+cp+1!=4)continue;
		int nx1=x-dx[d]*(cn+1),ny1=y-dy[d]*(cn+1),nx2=x+dx[d]*(cp+1),ny2=y+dy[d]*(cp+1);
		bool o1=nx1>=1&&nx1<=N&&ny1>=1&&ny1<=N&&!bd[nx1][ny1];
		bool o2=nx2>=1&&nx2<=N&&ny2>=1&&ny2<=N&&!bd[nx2][ny2];
		if(o1&&o2)return -1; //活四
		if(o1)return nx1*100+ny1;
		if(o2)return nx2*100+ny2;
		return 0; //死四
	}
	return 0;
}
int compoundWin(int m,int c){ //m落c是否【不可解】:双四/四三(双三不算!见下)
	//无禁手下双三只是强威胁,不是强制胜:对手可以冲四反先,逼我方先堵,
	//双三的活三链就断了。只有"两个四"(两头都成五)与"四+活三"(四必被堵,活三随即成活四)不可解。
	//历史bug:把双三也算即时胜 -> 验证器测出72%的"必胜"声明是假的,引擎自以为赢乱下
	int f4=0,o3=0;
	for(int d=0;d<4;d++){
		int t=typeDir(m/100,m%100,d,c);
		if(t==T_O4||t==T_F4)f4++;
		if(t==T_O3)o3++;
	}
	return f4>=2||(f4>=1&&o3>=1);
}
bool vcf(int att,int dep){
	if(++vcfNodes>vcfNodeCap||dep>VCF_MAXD)return 0;
	//每个节点做全盘成五点扫描(winPoint是O(225x4)),必须能被打断:
	//否则中局一个根层VCF探测就能吃掉整步时间(历史bug:导致searchBest返回0=无着法)
	if((vcfNodes&2047)==0&&vcfStop())return 0;
	int w=winPoint(att);
	if(w){ //att成五
		if(dep==0)firstMv=w;
		return 1;
	}
	if(winPoint(3-att))return 0; //def成五,att解不了
	vector<pair<int,int> >v;
	genNear(att,T_O3,v);
	for(int i=0;i<v.size();i++){
		int t=v[i].first,m=v[i].second;
		if(compoundWin(m,att)){ //双四/四三/双三,无解
			if(dep==0)firstMv=m;
			return 1;
		}
		if(t==T_O3)continue; //纯活三不进冲四链
		bd[m/100][m%100]=att; evOnPut(m/100,m%100);
		if(winPoint(3-att)){ //def有成五,此线失败
			bd[m/100][m%100]=0; evOnUndo(m/100,m%100,att);
			continue;
		}
		if(t==T_O4){ //活四,两头堵不过来
			bd[m/100][m%100]=0; evOnUndo(m/100,m%100,att);
			if(dep==0)firstMv=m;
			return 1;
		}
		int bp=blockPoint(m,att);
		if(bp<=0){ //该方向其实是死四/无堵点:不是真冲四,此线放弃
			bd[m/100][m%100]=0; evOnUndo(m/100,m%100,att);
			continue;
		}
		bd[bp/100][bp%100]=3-att; evOnPut(bp/100,bp%100);
		bool ok=vcf(att,dep+1);
		bd[bp/100][bp%100]=0; evOnUndo(bp/100,bp%100,3-att);
		bd[m/100][m%100]=0; evOnUndo(m/100,m%100,att);
		if(ok){
			if(dep==0)firstMv=m;
			return 1;
		}
	}
	return 0;
}
bool vcfWin(int c,int&winmv,int timeMs){
	NnuePauseGuard _nnPause; //2026-12-19: VCF不读NNUE评估, 跳过累加器更新(收手后盘面复原, 累加器仍一致)
	vcfNodes=0;firstMv=0;vcfTimeLimit=timeMs;
	vcfT0=chrono::steady_clock::now();
	bool ok=vcf(c,0);
	winmv=ok?firstMv:0;
	return ok;
}
