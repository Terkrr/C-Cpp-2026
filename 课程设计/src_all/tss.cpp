#include<bits/stdc++.h>
using namespace std;
#include"threat.h"
#include"tss.h"
#include"eval.h"

//2026-11-18 第一版: 只做"威胁集合 + 防守点集合 + 重叠判定", 不进搜索。
//设计要点:
//  1. 防守点不靠棋型名字猜(跳活三 X.XXX 的挡点在中缝, 两端是错的),
//     一律"落子后重判 typeDir 有没有退化"来验证 -> 慢, 但不会漏。
//  2. 显式算"一手造成的全部威胁", 这是完整 TSS 的节点标签;
//     现有 vct/pointType 只用 min(四方向) 压成单一类型, 复合威胁的信息被抹掉了。

static int tssDbgOn(){
	static int v=-1;
	if(v<0){const char*e=getenv("TSSDBG");v=e?atoi(e):0;}
	return v;
}

//有缓存走缓存(O(1)), 没缓存直接扫棋盘(只在独立测试时发生)
static inline int tdir(int x,int y,int d,int c){
	return evReady()?typeDirCached(x,y,d,c):typeDir(x,y,d,c);
}

//枚举方向 d 上能消除该威胁的空点。
//判据: 落防守子后重判 tdir(mx,my,d,att), 类型数值变大(变不致命)即算挡住。
//搜索范围 ±6: 威胁的最大影响力窗口是 11 格(m 两侧各 5), ±6 足够覆盖所有能改判的点。
static void collectBlk(int mx,int my,int d,int att,int t,TssThreat&th){
	th.nb=0;
	int def=3-att;
	for(int s=-6;s<=6;s++){
		if(!s)continue;
		int qx=mx+dx[d]*s,qy=my+dy[d]*s;
		if(qx<1||qx>N||qy<1||qy>N)continue;
		if(bd[qx][qy])continue;
		bd[qx][qy]=def;
		if(evReady())evOnPut(qx,qy);
		int t2=tdir(mx,my,d,att);
		bd[qx][qy]=0;
		if(evReady())evOnUndo(qx,qy,def);
		if(t2>t&&th.nb<TSS_MAXBLK)th.blk[th.nb++]=qx*100+qy;
	}
}

int tssThreatSet(int m,int att,TssThreat out[TSS_MAXTH],int maxType){
	int mx=m/100,my=m%100;
	int n=0;
	if(!mx||!my||mx>N||my>N)return 0;
	if(bd[mx][my])return 0;					//m 必须为空
	for(int d=0;d<4;d++){
		int t=tdir(mx,my,d,att);
		if(t>maxType)continue;				//只收威胁等级 <=maxType 的
		if(n>=TSS_MAXTH)break;
		TssThreat&th=out[n];
		th.dir=d;th.type=t;th.nb=0;
		if(t>T_O4)collectBlk(mx,my,d,att,t,th);	//成五/活四: 无解, blk 留空
		n++;
	}
	return n;
}

bool tssBlkOverlap(const TssThreat&a,const TssThreat&b){
	for(int i=0;i<a.nb;i++)for(int j=0;j<b.nb;j++)
		if(a.blk[i]==b.blk[j])return true;
	return false;
}

//防守方是否有"反先"手段: 能一手造出冲四/活四/成五的点。
//复合威胁判定若忽略这一条会虚报: 攻击方落 m 后, 防守方一手冲四逼他回防, 威胁链当场断。
int tssCounterFour(int att){
	int def=3-att;
	int x0,x1,y0,y1;scanRange(x0,x1,y0,y1,4);
	int cnt=0;
	for(int x=x0;x<=x1;x++)for(int y=y0;y<=y1;y++){
		if(bd[x][y]||!nearStone(x,y))continue;
		if(tdir(x,y,0,def)<=T_F4)cnt++;
		else{
			bool hit=0;
			for(int d=1;d<4;d++)if(tdir(x,y,d,def)<=T_F4){hit=1;break;}
			if(hit)cnt++;
		}
	}
	return cnt;
}

int tssCompoundAt(int m,int att){
	TssThreat th[TSS_MAXTH];
	int n=tssThreatSet(m,att,th,T_O3);
	if(n<2)return 0;
	//2026-11-18 修正: 先查反先。防守方能一手造冲四就必须回防, 复合威胁当场作废。
	//这一条不补, 中盘局面会大量虚报(实测 15 子局面报 2 个双杀, 实际防守方有 5 个反先点, 一个都不成立)。
	if(tssCounterFour(att)>0)return 0;
	int o3a=-1,o3b=-1,f4cnt=0;
	for(int i=0;i<n;i++){
		if(th[i].type<=T_O4)return 3;		//成五/活四: 立即胜
		if(th[i].type==T_F4)f4cnt++;
		else if(th[i].type==T_O3){
			if(o3a<0)o3a=i;
			else if(o3b<0)o3b=i;
		}
	}
	if(f4cnt>=2)return 3;					//双四: 两个独立堵点, 只能挡一个
	//四三: 冲四只有一个堵点; 若该堵点能同时压住活三, 对手一手就解决了, 不算必杀
	if(f4cnt>=1&&o3a>=0){
		bool covered=0;
		for(int i=0;i<n&&!covered;i++){
			if(th[i].type!=T_F4)continue;
			for(int j=0;j<th[i].nb&&!covered;j++)
				for(int k=0;k<th[o3a].nb;k++)
					if(th[i].blk[j]==th[o3a].blk[k]){covered=1;break;}
		}
		if(!covered)return 2;
	}
	//双三: 两条活三的防点若完全不重叠, 对手一手只能挡一条 -> 必杀
	if(o3a>=0&&o3b>=0&&!tssBlkOverlap(th[o3a],th[o3b]))return 1;
	return 0;
}

static const char* tname(int t){
	switch(t){
		case T_FIVE:return "FIVE";
		case T_O4:  return "O4";
		case T_F4:  return "F4";
		case T_O3:  return "O3";
		case T_S3:  return "S3";
		case T_O2:  return "O2";
	}
	return "NONE";
}

void tssDump(int m,int att,const char*tag){
	TssThreat th[TSS_MAXTH];
	int n=tssThreatSet(m,att,th,T_O3);
	if(n<=0)return;
	fprintf(stderr,"[tss] %s m=%d,%d att=%d threats=%d\n",tag?tag:"",m/100,m%100,att,n);
	for(int i=0;i<n;i++){
		fprintf(stderr,"[tss]   d=%d %s blk(%d):",th[i].dir,tname(th[i].type),th[i].nb);
		for(int j=0;j<th[i].nb;j++)fprintf(stderr," %d,%d",th[i].blk[j]/100,th[i].blk[j]%100);
		fputc('\n',stderr);
	}
	fprintf(stderr,"[tss]   compound=%d\n",tssCompoundAt(m,att));
}
