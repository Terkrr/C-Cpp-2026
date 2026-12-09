#include<bits/stdc++.h>
using namespace std;
#include"board.h"
#include"threat.h"
#include"eval.h"
#include"tss.h"
#include"vcf.h"
#include"vct.h"

//2026-11-18 TSS 性能台
//目的: 量出 tssCompoundAt 单次成本, 折算成"相当于多少个搜索节点"
//用法: tss_bench.exe < pos.txt        (BOARD 协议, 0-index, 末行 DONE)
//环境变量 TSSBENCH_REPS 默认 8

static inline long long nowNs(){
	return chrono::duration_cast<chrono::nanoseconds>(
		chrono::steady_clock::now().time_since_epoch()).count();
}

int main(){
	string line;int x,y,c;
	vector<pair<int,int> > st;
	bool inB=false;
	while(getline(cin,line)){
		if(line=="BOARD"){inB=true;continue;}
		if(line=="DONE")break;
		if(!inB)continue;
		if(sscanf(line.c_str(),"%d,%d,%d",&x,&y,&c)==3){
			bd[x+1][y+1]=c;
			st.push_back(make_pair(x+1,y+1));
		}
	}
	if(st.empty()){printf("空盘, 无可测点\n");return 0;}
	syncBBox();evRebuild();
	int turn=(st.size()%2==0)?1:2;

	int reps=8;
	const char*e=getenv("TSSBENCH_REPS");if(e)reps=atoi(e);

	vector<int> cand;
	int x0,x1,y0,y1;scanRange(x0,x1,y0,y1,4);
	for(int px=x0;px<=x1;px++)for(int py=y0;py<=y1;py++)
		if(!bd[px][py]&&nearStone(px,py))cand.push_back(px*100+py);
	int nc=(int)cand.size();

	printf("局面: %d 子, 轮到 %s, 候选点 %d, reps=%d\n",
		(int)st.size(),turn==1?"黑":"白",nc,reps);
	printf("------------------------------------------------------------\n");

	volatile long long sink=0;

	//1) 基础单位: typeDirCached 查表
	{
		long long t0=nowNs();
		for(int r=0;r<reps;r++)for(int i=0;i<nc;i++){
			int m=cand[i],px=m/100,py=m%100;
			for(int d=0;d<4;d++)sink+=typeDirCached(px,py,d,turn);
		}
		long long dt=nowNs()-t0;
		double calls=(double)reps*nc*4;
		printf("typeDirCached       %8.1f ns/次     (%lld 次)\n",dt/calls,(long long)calls);
	}

	//2) tssThreatSet: 4 方向各一次 tdir, 冲四/活四还要枚举 12 个挡点
	{
		TssThreat th[TSS_MAXTH];
		long long t0=nowNs();long long tot=0;
		for(int r=0;r<reps;r++)for(int i=0;i<nc;i++)
			tot+=tssThreatSet(cand[i],turn,th,T_O3);
		long long dt=nowNs()-t0;
		sink+=tot;
		printf("tssThreatSet        %8.1f ns/次     (%lld 次)\n",
			(double)dt/(reps*(double)nc),(long long)reps*nc);
	}

	//3) tssCounterFour: 扫 bbox 内全部近子空点
	{
		long long t0=nowNs();long long tot=0;
		for(int r=0;r<reps;r++)tot+=tssCounterFour(turn);
		long long dt=nowNs()-t0;
		sink+=tot;
		printf("tssCounterFour      %8.1f ns/次     (%d 次)  反先点=%lld\n",
			(double)dt/reps,reps,tot/reps);
	}

	//4) tssCompoundAt 全候选平均(多数点 n<2 提前返回)
	{
		long long t0=nowNs();long long tot=0;long long nz=0;
		for(int r=0;r<reps;r++)for(int i=0;i<nc;i++){
			int v=tssCompoundAt(cand[i],turn);
			if(v>0)nz++;
			tot+=v;
		}
		long long dt=nowNs()-t0;
		sink+=tot;
		printf("tssCompoundAt       %8.1f ns/次     (%lld 次)  命中 %lld\n",
			(double)dt/(reps*(double)nc),(long long)reps*nc,nz);
	}

	//4b) 单点分布: 区分"每点都贵"还是"少数点极贵"
	{
		vector<pair<long long,int> > t;
		for(int i=0;i<nc;i++){
			long long t0=nowNs();
			for(int r=0;r<reps;r++)sink+=tssCompoundAt(cand[i],turn);
			t.push_back(make_pair((nowNs()-t0)/reps,cand[i]));
		}
		sort(t.rbegin(),t.rend());
		long long sum=0;for(size_t i=0;i<t.size();i++)sum+=t[i].first;
		printf("单点分布(降序 ns):");
		for(size_t i=0;i<t.size()&&i<6;i++)
			printf(" (%d,%d)=%lld",t[i].second/100,t[i].second%100,t[i].first);
		printf("\n         中位 %lld  平均 %lld  最贵点占全盘 %.0f%%  最便宜 %lld\n",
			t[t.size()/2].first,sum/(long long)nc,
			100.0*t[0].first/(double)(sum?sum:1),t.back().first);
	}

	//5) 最坏情形: 只对"2 个以上威胁"的热点重复调
	{
		vector<int> hot;
		TssThreat th[TSS_MAXTH];
		for(int i=0;i<nc;i++)
			if(tssThreatSet(cand[i],turn,th,T_O3)>=2)hot.push_back(cand[i]);
		if(hot.empty())printf("热点成本            无 2 威胁点, 跳过\n");
		else{
			int hreps=reps*4;
			long long t0=nowNs();long long tot=0;
			for(int r=0;r<hreps;r++)for(size_t i=0;i<hot.size();i++)
				tot+=tssCompoundAt(hot[i],turn);
			long long dt=nowNs()-t0;
			sink+=tot;
			printf("tssCompoundAt(热点) %8.1f ns/次     (%d 点 x %d 轮) 最坏单点成本\n",
				(double)dt/(hreps*(double)hot.size()),(int)hot.size(),hreps);
		}
	}

	//6) VCT 对照
	{
		int mv=0;
		long long t0=nowNs();
		bool ok=vctWin(turn,200,mv);
		long long dt=nowNs()-t0;
		long long nn=vctNodes;
		printf("------------------------------------------------------------\n");
		printf("VCT(200节点上限)    %s nodes=%lld  %lld us  -> %.0f ns/节点\n",
			ok?"必杀":"未找到",nn,dt/1000,nn>0?(double)dt/nn:0.0);
	}
	if(sink==-12345)printf("");
	return 0;
}
