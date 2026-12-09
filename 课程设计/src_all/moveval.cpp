// moveval.cpp —— 走子质量评测(2026-10-29)
// 思路: 同一批局面, 让我们的引擎在固定时间内选一手, 落下去之后
//       问 Rapfi "现在这局面值多少"。因为落子后轮到对手走,
//       所以 Rapfi 的分数取负 = 我方走完这一手后的局面价值。
// 用途: 比较两套评估权重的"走子质量", 比整盘胜负灵敏得多
//       (我们整体实力远低于 Rapfi, 整盘胜率长期是 0%, 测不出差别)。
// 输出: 每个局面一行 "序号 我方着法 我方得分(越大越好)"
#include<bits/stdc++.h>
using namespace std;
#include"board.h"
#include"search.h"
#include"pb.h"

int main(int argc,char**argv){
	string exe="../engines/rapfi25/pbrain-rapfi_avxvnni.exe",wd="../engines/rapfi25";
	string in="positions.txt",out="moves.txt";
	int ta=100,tb=150,limit=150;
	for(int i=1;i<argc;i++){
		string a=argv[i];
		if(a=="-xb"&&i+1<argc)exe=argv[++i];
		else if(a=="-wd"&&i+1<argc)wd=argv[++i];
		else if(a=="-f"&&i+1<argc)in=argv[++i];
		else if(a=="-o"&&i+1<argc)out=argv[++i];
		else if(a=="-ta"&&i+1<argc)ta=atoi(argv[++i]);
		else if(a=="-tb"&&i+1<argc)tb=atoi(argv[++i]);
		else if(a=="-n"&&i+1<argc)limit=atoi(argv[++i]);
	}
	FILE*fi=fopen(in.c_str(),"r");if(!fi){printf("打不开 %s\n",in.c_str());return 1;}
	FILE*fo=fopen(out.c_str(),"w");if(!fo){printf("写不了 %s\n",out.c_str());return 1;}
	PbEngine e;
	if(pbStart(e,exe,wd,15,ta,1)!=0){printf("启动引擎失败\n");return 1;}
	printf("我们 %dms / Rapfi %dms, 局面上限 %d\n",ta,tb,limit);

	char line[4096];
	int done=0,skip=0;
	while(fgets(line,sizeof line,fi)&&done<limit){
		vector<int>mv;int n0=0;
		char*p=line;
		while(*p==' '||*p=='\t')p++;
		if(!*p||*p=='\n')continue;
		n0=(int)strtol(p,&p,10);
		for(int i=0;i<n0*2;i++){
			while(*p==' '||*p=='\t')p++;
			if(!*p||*p=='\n'||*p=='\r')break;
			mv.push_back((int)strtol(p,&p,10));
		}
		if((int)mv.size()!=n0*2||n0<4)continue;

		clr();pbHistClear();
		bool bad=false;
		for(int i=0;i<n0;i++){
			int x=mv[i*2],y=mv[i*2+1];
			if(x<1||x>N||y<1||y>N||bd[x][y]){bad=true;break;}
			put(x,y);                 //put 内部会切换行棋方
			pbHistPush(x*100+y);
		}
		if(bad){skip++;continue;}

		int sc=0;
		int m=searchBest(24,3000000,ta,sc);
		if(!m){skip++;continue;}
		put(m/100,m%100);
		pbHistPush(m);
		int okr=pbThink(e,tb*6+3000);
		int ev=okr?pbLastEval():0;
		if(!okr){skip++;continue;}
		//落子后轮到对手, EVAL 是对手视角 -> 取负得我方视角
		fprintf(fo,"%d %d %d %d\n",done,m,-ev,sc);
		fflush(fo);
		done++;
		if(done%25==0){printf("  %d\n",done);fflush(stdout);}
	}
	fclose(fi);fclose(fo);
	pbStop(e);
	printf("完成 %d 个, 跳过 %d\n",done,skip);
	return 0;
}
