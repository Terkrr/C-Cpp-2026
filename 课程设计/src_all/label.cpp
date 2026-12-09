// label.cpp —— 局面标定工具(2026-10-29)
// 作用: 对每个局面 (a) 用我们自己的评估抽出 9 类棋型计数, (b) 问 Rapfi 要 INFO EVAL,
//       输出成一行, 供 Python 做最小二乘拟合 gW[9]。
// 为什么要这个: 我们的评估是"计数 x 权重"的线性形式, 权重是唯一未知量;
// 让冠军引擎给每个局面打分, 权重就有出处了, 不再是我拍脑袋。
//
// 输入格式(每行一个局面):  n x1 y1 x2 y2 ... xn yn      (内部坐标 1..15, 按落子顺序)
// 输出格式: n stm eval winrate move  b0..b8  w0..w8
//   stm     = 轮到谁走(1黑 2白)
//   eval    = Rapfi 的 INFO EVAL(它自己口径, 通常是"行棋方视角")
//   winrate = Rapfi 的 INFO WINRATE * 10000
//   b*/w*   = 黑/白 9 类棋型计数(五,O4,F4,双四,四三,双三,O3,S3,O2)
#include<bits/stdc++.h>
using namespace std;
#include"board.h"
#include"eval.h"
#include"pb.h"

int main(int argc,char**argv){
	string exe="../engines/rapfi25/pbrain-rapfi_avxvnni.exe";
	string wd ="../engines/rapfi25";
	string in ="",out="labels.txt";
	int turnMs=120,limit=100000,size=15;
	for(int i=1;i<argc;i++){
		string a=argv[i];
		if(a=="-xb"&&i+1<argc)exe=argv[++i];
		else if(a=="-wd"&&i+1<argc)wd=argv[++i];
		else if(a=="-f"&&i+1<argc)in=argv[++i];
		else if(a=="-o"&&i+1<argc)out=argv[++i];
		else if(a=="-tb"&&i+1<argc)turnMs=atoi(argv[++i]);
		else if(a=="-n"&&i+1<argc)limit=atoi(argv[++i]);
	}
	if(in.empty()){printf("用法: label -f positions.txt [-o labels.txt] [-tb 120] [-n 2000]\n");return 1;}
	FILE*fi=fopen(in.c_str(),"r");
	if(!fi){printf("打不开 %s\n",in.c_str());return 1;}
	FILE*fo=fopen(out.c_str(),"w");
	if(!fo){printf("写不了 %s\n",out.c_str());return 1;}

	PbEngine e;
	if(pbStart(e,exe,wd,size,turnMs,1)!=0){printf("启动引擎失败: %s\n",exe.c_str());return 1;}
	printf("引擎已启动, 每局面 %d ms\n",turnMs);

	char line[4096];
	int done=0,skipped=0;
	while(fgets(line,sizeof line,fi)&&done<limit){
		vector<int>mv;
		int n0=0;
		{
			char*p=line;
			while(*p==' '||*p=='\t')p++;
			if(!*p||*p=='\n'||*p=='\r'){skipped++;continue;}
			n0=(int)strtol(p,&p,10);           //行首是手数
			for(int i=0;i<n0*2;i++){
				while(*p==' '||*p=='\t')p++;
				if(!*p||*p=='\n'||*p=='\r')break;
				mv.push_back((int)strtol(p,&p,10));
			}
		}
		if((int)mv.size()!=n0*2||n0<4||n0>60){skipped++;continue;}
		int n=n0;
		clr();
		pbHistClear();
		bool bad=false;
		for(int i=0;i<n;i++){
			int x=mv[i*2],y=mv[i*2+1];
			if(x<1||x>N||y<1||y>N||bd[x][y]){bad=true;break;}
			bd[x][y]=(i%2==0)?1:2;
			pbHistPush(x*100+y);
		}
		if(bad){skipped++;continue;}
		int stm=(n%2==0)?1:2;
		int cb[9],cw[9];
		evalFeatures(1,cb);
		evalFeatures(2,cw);
		//配对计数: cnt[i][j] = 该点 黑方最强棋型=i 且 白方最强棋型=j 的个数(i,j 0..9, 9=无棋型)
		int cnt[10][10];
		for(int i=0;i<10;i++)for(int j=0;j<10;j++)cnt[i][j]=0;
		evalPairCounts(cnt);
		int mvAi=pbThink(e,turnMs*6+2000);
		int ev=pbLastEval(),wr=pbLastWin();
		if(!mvAi){skipped++;continue;}
		fprintf(fo,"%d %d %d %d %d",n,stm,ev,wr,mvAi);
		for(int k=0;k<9;k++)fprintf(fo," %d",cb[k]);
		for(int k=0;k<9;k++)fprintf(fo," %d",cw[k]);
		for(int i=0;i<10;i++)for(int j=0;j<10;j++)fprintf(fo," %d",cnt[i][j]);
		fprintf(fo,"\n");
		done++;
		if(done%100==0){printf("  已标定 %d 个局面\n",done);fflush(stdout);}
	}
	fclose(fi);fclose(fo);
	pbStop(e);
	printf("完成: %d 个局面, 跳过 %d\n",done,skipped);
	return 0;
}
