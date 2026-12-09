#include<bits/stdc++.h>
using namespace std;
#include"board.h"
#include"threat.h"
#include"vcf.h"
#include"vct.h"
#include"eval.h"
#include"search.h"
#include"opening.h"
//必胜声明验证器:引擎说"我有强制杀"时,穷举对手所有应手,逐个检查是否仍有杀
//任何一个应手能逃掉 => 该"必胜"是假杀(必须修,否则AI会自以为赢而乱下)
//用法: verify [-n 局数] [-t ms] [-r 随机度]
int claims=0,fakes=0;
int verTime=60;

void dumpBoard(){
	for(int x=1;x<=N;x++){
		printf("   ");
		for(int y=1;y<=N;y++)printf("%c",bd[x][y]==1?'X':bd[x][y]==2?'O':'.');
		printf("\n");
	}
}
//检查"我落m后对手全部应手都无法逃脱"
bool verifyKill(int me,int m,int&badReply){
	int opp=3-me;
	bd[m/100][m%100]=me;
	int oldpl=pl;
	bool ok=1;badReply=0;
	for(int x=1;x<=N&&ok;x++)for(int y=1;y<=N;y++){
		if(bd[x][y])continue;
		bool near=0; //对手只可能在威胁附近应手(远处应手等于放弃,不可能逃杀)
		for(int a=-2;a<=2&&!near;a++)for(int b=-2;b<=2;b++){
			int p=x+a,q=y+b;
			if(p<1||p>N||q<1||q>N)continue;
			if(bd[p][q]){near=1;break;}
		}
		if(!near)continue;
		bd[x][y]=opp;
		if(win(x,y)){ //对手这一手就成五:我们这个"必胜"根本没挡住
			bd[x][y]=0;ok=0;badReply=x*100+y;break;
		}
		pl=me;
		int mv,sc=0;
		bool still=vcfWin(me,mv,verTime)||vctWin(me,verTime*3,mv);
		if(!still){
			searchBest(4,300000,verTime*3,sc);
			still=sc>=WINV-500;
		}
		bd[x][y]=0;
		if(!still){ok=0;badReply=x*100+y;break;}
	}
	bd[m/100][m%100]=0;
	pl=oldpl;
	return ok;
}
int main(int argc,char**argv){
	int games=2,r=1,timeMs=300;
	for(int i=1;i<argc;i++){
		string a=argv[i];
		if(a=="-n"&&i+1<argc)games=atoi(argv[++i]);
		else if(a=="-t"&&i+1<argc)timeMs=atoi(argv[++i]);
		else if(a=="-r"&&i+1<argc)r=atoi(argv[++i]);
	}
	OB.initZob();
	if(!OB.load("opening_book_l2.txt"))OB.load("opening_book.txt");
	printf("=== 必胜声明验证 (每步%dms, %d局) ===\n",timeMs,games);
	fflush(stdout);
	mt19937 rng(20261026);
	int totalMoves=0;
	for(int g=0;g<games;g++){
		clr();
		int moves=0;
		while(1){
			bool full=1;
			for(int x=1;x<=N&&full;x++)for(int y=1;y<=N;y++)if(!bd[x][y]){full=0;break;}
			if(full)break;
			int me=pl,mv=0,sc=0;
			if(moves==1){
				vector<int>c;
				for(int x=7;x<=9;x++)for(int y=7;y<=9;y++)if(legal(x,y))c.push_back(x*100+y);
				mv=c[rng()%c.size()];
			}else if(me==1&&OB.size()){
				int bs,bm=OB.query(bs);
				if(bm&&legal(bm/100,bm%100))mv=bm;
			}
			bool isClaim=0;
			if(!mv){
				mv=searchBest(8,3000000,timeMs,sc);
				if(sc>=WINV-500)isClaim=1;
			}
			if(mv==0||!legal(mv/100,mv%100)){printf("  违规\n");break;}
			if(isClaim){
				claims++;
				int bad=0;
				if(!verifyKill(me,mv,bad)){
					fakes++;
					printf("[假杀] 局%d 第%d手 me=%d mv=(%d,%d) 对手(%d,%d)可逃\n",
						g+1,moves+1,me,mv/100,mv%100,bad/100,bad%100);
					dumpBoard();
					fflush(stdout);
				}else{
					printf("  [真杀] 局%d 第%d手 (%d,%d) 全应手无解\n",g+1,moves+1,mv/100,mv%100);
					fflush(stdout);
				}
			}
			put(mv/100,mv%100);
			moves++;totalMoves++;
			if(win(mv/100,mv%100)){printf("局%d 结束:%s胜 %d手\n",g+1,me==1?"黑":"白",moves);break;}
		}
	}
	printf("\n共%d手, 必胜声明%d次, 假杀%d次\n",totalMoves,claims,fakes);
	return fakes?1:0;
}
