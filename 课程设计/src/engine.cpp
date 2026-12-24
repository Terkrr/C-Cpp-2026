// 协议引擎: 把本项目搜索包装成 Piskvork/gomocup 协议服务端。
// 用途:
//   1) 让新旧两版引擎"等时对打"(bench -xa/-xb 直接比棋力, 这是检验优化的唯一硬标准)
//   2) 挂 Piskvork 图形界面做课程演示
// 协议子集: START/BOARD+TURN/END/ABOUT/INFO(忽略)
//   输入棋盘坐标是 0-based, 本项目内部是 1-based, 需要 ±1
//   输出着法 "x,y" 后必须再输出一行 DONE 表示思考结束
#include<bits/stdc++.h>
using namespace std;
#include"board.h"
#include"search.h"
#include"eval.h"
#include"nnue.h"   //2026-12-10: ENDBG 审计累加器与全量重算是否一致
static int timeMs=1000,dep=20;
static void say(const string&s){printf("%s\n",s.c_str());fflush(stdout);}
static void think(){
	int sc=0;
	int mv=searchBest(dep,100000000LL,timeMs,sc); //2026-12-16: 节点上限3M→1亿
	if(!mv){ //兜底: 随便找个空点, 绝不返回非法着法
		for(int x=1;x<=N&&!mv;x++)for(int y=1;y<=N;y++)if(!bd[x][y]){mv=x*100+y;break;}
	}
	if(getenv("ENDBG")){
		int ea=nnueReady()?nnueEvalAcc(pl):0,ef=nnueReady()?nnueEval(pl):0;
		fprintf(stderr,"[engine] mv=%d score=%d time=%dms nodes=%lld dep=%d",mv,sc,timeMs,sNodes,lastDepth);
		if(nnueReady())fprintf(stderr," evacc=%d evfull=%d %s",ea,ef,ea==ef?"AUDIT-OK":"AUDIT-MISMATCH");
		fprintf(stderr,"\n");
	}
	say(to_string(mv/100-1)+","+to_string(mv%100-1));
	say("DONE");
}
int main(int argc,char**argv){
	for(int i=1;i<argc;i++){
		string a=argv[i];
		if(a=="-t"&&i+1<argc)timeMs=atoi(argv[++i]);
		if(a=="-d"&&i+1<argc)dep=atoi(argv[++i]);
	}
	{const char*e=getenv("DEPTH");if(e){int v=atoi(e);if(v>0)dep=v;}} //2026-12-19: 固定深度测试用(duel_random只传-t, 便于等深比较评估质量)
	clr();
	string line;
	vector<int> hist; //按落子顺序
	while(getline(cin,line)){
		if(line.empty())continue;
		if(line=="BOARD"){
			hist.clear();
			clr();
			int bc=0,wc=0;
			while(getline(cin,line)){
				if(line=="DONE")break;
				if(line.empty())continue;
				int x=-1,y=-1,c=0;
				if(sscanf(line.c_str(),"%d,%d,%d",&x,&y,&c)!=3)continue;
				if(x<0||x>=N||y<0||y>=N)continue;
				bd[x+1][y+1]=c; //协议按落子顺序给出, 颜色显式给出
				if(c==1)bc++;else if(c==2)wc++;
				hist.push_back((x+1)*100+(y+1));
			}
			syncBBox();
			//按黑白子数判定行棋方: 黑先, 黑子多则白走(兼容让两子黑先连走两手)
			pl=(bc>wc)?2:1;
			think();
		}
		else if(line.rfind("TURN ",0)==0){
			int x=-1,y=-1;
			if(sscanf(line.c_str()+5,"%d,%d",&x,&y)==2&&x>=0&&x<N&&y>=0&&y<N){
				put(x+1,y+1); //put 会翻转 pl
				think();
			}
		}
		else if(line=="BEGIN"){ clr(); pl=1; think(); }
		else if(line=="END"){ clr(); hist.clear(); say("DONE"); } //部分前端要求回 DONE
		else if(line=="ABOUT"){ say("name=\"gomoku-course\", author=\"course\", version=\"1.0\""); say("DONE"); }
		else if(line.rfind("INFO timeout_turn",0)==0){ timeMs=max(50,atoi(line.c_str()+17)); }
		else if(line.rfind("INFO",0)==0){ /* 其它 INFO 忽略 */ }
		else if(line=="QUIT"||line=="EXIT")break;
		//未知命令一律忽略(协议容错)
	}
	return 0;
}
