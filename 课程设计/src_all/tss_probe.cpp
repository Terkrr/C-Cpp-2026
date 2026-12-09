#include<bits/stdc++.h>
using namespace std;
#include"board.h"
#include"threat.h"
#include"eval.h"
#include"tss.h"
#include"vcf.h"
#include"vct.h"

//2026-11-18 离线探针: 只读局面, 打印"哪些点能造出复合威胁, 各自防线在哪"。
//用法: tss_probe.exe < 局面.txt
//  局面用 BOARD 协议(0-index), 首行 BOARD, 之后每行 x,y,c, 末行 DONE
//不接搜索、不改任何默认路径, 纯诊断工具。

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
static const char* cname(int v){
	if(v==1)return "双三";
	if(v==2)return "四三";
	if(v==3)return "双四/活四";
	return "无";
}

int main(int argc,char**argv){
	bool runVct=(argc>1&&string(argv[1])=="--vct");
	string line;
	vector<pair<int,int> > st;
	int x,y,cc;
	bool inB=false;
	while(getline(cin,line)){
		if(line=="BOARD"){inB=true;continue;}
		if(line=="DONE")break;
		if(!inB)continue;
		if(sscanf(line.c_str(),"%d,%d,%d",&x,&y,&cc)==3){
			int xx=x+1,yy=y+1;
			bd[xx][yy]=cc;
			st.push_back(make_pair(xx*100+yy,cc));
		}
	}
	if(st.empty()){printf("空盘: 无可分析的点\n");return 0;}
	syncBBox();
	evRebuild();
	int turn=(st.size()%2==0)?1:2;
	printf("局面: %d 子, 轮到 %s\n",(int)st.size(),turn==1?"黑":"白");

	//逐点列出"这一手造成了什么威胁"的明细(只看造出两个以上威胁的点)
	int x0,x1,y0,y1;scanRange(x0,x1,y0,y1,4);
	int nsingle=0,ncomp=0;
	vector<pair<int,int> > comps;
	for(int px=x0;px<=x1;px++)for(int py=y0;py<=y1;py++){
		if(bd[px][py]||!nearStone(px,py))continue;
		int m=px*100+py;
		TssThreat th[TSS_MAXTH];
		int n=tssThreatSet(m,turn,th,T_O3);
		if(n<=0){nsingle++;continue;}
		int r=tssCompoundAt(m,turn);
		if(r<=0){
			if(n>=2){
				printf("  (%2d,%2d) %d条威胁但不构成必杀:",px,py,n);
				for(int i=0;i<n;i++)printf(" %s",tname(th[i].type));
				puts("");
			}
			continue;
		}
		ncomp++;
		comps.push_back(make_pair(m,r));
		printf("  (%2d,%2d) %s",px,py,cname(r));
		for(int i=0;i<n;i++){
			printf(" | d%d %s blk[",th[i].dir,tname(th[i].type));
			for(int j=0;j<th[i].nb;j++)printf("%s%d,%d",j?",":"",th[i].blk[j]/100,th[i].blk[j]%100);
			printf("]");
		}
		puts("");
	}
	printf("防守方(对手)反先点: %d 个\n",tssCounterFour(turn));
	printf("合计: 复合威胁点 %d 个; 其余紧贴空点 %d 个无威胁\n",ncomp,nsingle);
	if(ncomp==0)printf("(该局面下 %s 方没有一手双杀)\n",turn==1?"黑":"白");
	if(runVct){
		int mv=0;
		auto t0=chrono::steady_clock::now();
		bool ok=vctWin(turn,200,mv);
		long long ms=chrono::duration_cast<chrono::milliseconds>(chrono::steady_clock::now()-t0).count();
		printf("VCT: %s  mv=%d,%d  nodes=%lld  %lldms\n",ok?"判胜":"未找到",mv/100,mv%100,vctNodes,ms);
	}
	return 0;
}
