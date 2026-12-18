#include<bits/stdc++.h>
using namespace std;
#include"board.h"
#include"search.h"
#include"eval.h"
//五子棋AI主程序
//用法: gomoku [模式] [-t 毫秒] [-d 深度]
//  模式: white(默认,人执白AI执黑) black(人执黑AI执白) ai(AI执黑vsAI执白)
//  例: gomoku -t 3000   人白AI黑,每步3秒
int lastMv=0; //最后一手编码,棋盘上以*高亮
char hdr[160]; //本步信息,清屏后第一行显示
void printBoard(){
	system("cls"); //每步清屏重绘,只看当前局面
	if(hdr[0])printf("%s\n",hdr);
	printf("     ");
	for(int y=1;y<=N;y++)printf("%4d",y); //列号4字符宽,两位数不挤
	printf("\n");
	for(int x=1;x<=N;x++){
		printf("%4d ",x); //行号4字符宽
		for(int y=1;y<=N;y++){
			char c=bd[x][y]==1?'X':bd[x][y]==2?'O':' ';
			if(x*100+y==lastMv)c='*'; //最后一手高亮
			printf("|%3c",c);
		}
		printf("|\n"); //竖线保列对齐,不画横线:总高17行,任何默认窗口都放得下
	}
}
int parseMove(string s,int&x,int&y){ //支持 "8 8" "8,8"
	for(int i=0;i<s.size();i++)if(s[i]==',')s[i]=' ';
	stringstream ss(s);
	if(ss>>x>>y&&legal(x,y))return 1;
	return 0;
}
int aiThink(int timeMs,int dep){ //返回AI着法并落子,信息写入hdr
	printf("AI(%s)思考中...\n",pl==1?"黑":"白");
	int c=pl; //落子前方
	int sc=0,mv=0;
	//2026-10-28: 开局库整体移除。实测对实战第5手起无覆盖(白2走非定式点即脱链),
	//价值不足以抵消维护成本,全部交给搜索。
	mv=searchBest(dep,100000000LL,timeMs,sc); //2026-12-16: 节点上限3M→1亿, 防止长时限档撞上限提前返回
	//2026-12-18: 超时/异常情况下必须仍返回合法落点(引擎协议不允许空着法)
	if(!mv||mv/100<1||mv/100>N||mv%100<1||mv%100>N||!legal(mv/100,mv%100)){mv=fallbackMove();sc=0;}
	if(!mv||!legal(mv/100,mv%100))return 0;
	put(mv/100,mv%100);
	lastMv=mv;
	sprintf(hdr,"AI(%s) -> %d,%d [搜索 score=%d nodes=%lld]",c==1?"黑":"白",mv/100,mv%100,
		sc,sNodes);
	return mv;
}
int main(int argc,char**argv){
	string mode="white";
	int timeMs=3000,dep=64; //2026-12-16: 原10层上限会提前返回(秒下), 改64只受时间控制
	for(int i=1;i<argc;i++){
		string a=argv[i];
		if(a=="black"||a=="white"||a=="ai")mode=a;
		else if(a=="-t"&&i+1<argc)timeMs=atoi(argv[++i]);
		else if(a=="-d"&&i+1<argc)dep=atoi(argv[++i]);
		else if(a=="-nnue")_putenv("NNUE=1"); //2026-12-18: 启用神经网络评估(NNUE), 需配 NNUEFILE 或 weights.bin
	}
	clr();
	hdr[0]=0;
	printf("========================================\n");
	printf("  无禁手五子棋AI  (X=黑 O=白)\n");
	printf("  模式:%s  思考:%dms/步  深度:%d\n",mode.c_str(),timeMs,dep);
	printf("  AI执黑先手,你执白应战\n");
	printf("  轮到你时输入: 行 列  (如 8 8),输入q退出\n");
	printf("========================================\n");
	printBoard();
	int aiColor=(mode=="black")?2:1; //white模式AI执黑,black模式AI执白
	int moves=0;
	while(1){
		bool full=1;
		for(int x=1;x<=N&&full;x++)for(int y=1;y<=N;y++)if(!bd[x][y]){full=0;break;}
		if(full){printf("和棋\n");break;}
		if(pl==aiColor||mode=="ai"){ //AI走(白方在ai模式下也AI走)
			int mv=aiThink(timeMs,dep);
			if(!mv){printf("AI无着法\n");break;}
			moves++;
			printBoard();
			if(win(mv/100,mv%100)){printf("AI(%s)五子连珠,AI胜!\n",pl==1?"白":"黑");break;}
			continue;
		}
		printf("请落子(行 列, q=退出): ");
		string line;
		if(!getline(cin,line))break;
		if(line=="q"||line=="quit"||line=="exit"){printf("已退出\n");break;}
		int x,y;
		if(!parseMove(line,x,y)){printf("非法输入,重新输入\n");continue;}
		put(x,y);
		lastMv=x*100+y;
		moves++;
		sprintf(hdr,"你(%s) -> %d,%d",(3-aiColor)==1?"黑":"白",x,y);
		printBoard();
		if(win(x,y)){printf("你赢了!\n");break;}
	}
	printf("共%d手\n",moves);
	return 0;
}
