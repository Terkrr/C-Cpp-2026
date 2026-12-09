#include<bits/stdc++.h>
using namespace std;
#include"eval.h"
#define CHK(e) do{if(!(e)){printf("FAIL line %d: %s\n",__LINE__,#e);return 1;}}while(0)
int main(){
	//契约(2026-10-30 增量评估): 测试/工具直接改 bd 不走 evOnPut, 缓存会过期,
	//每次手工摆盘后必须调 evRebuild()(引擎内部由 searchBest 自动做, 无需关心)
	//1. 单活三分值高于单眠三;活四点=SC[T_O4]
	clr();bd[8][5]=bd[8][6]=bd[8][7]=1;
	CHK(pointVal(8,4,1)==SC[T_O4]);   //(8,4)落黑成活四
	CHK(pointVal(8,8,1)==SC[T_O4]);   //(8,8)落黑成活四
	CHK(pointVal(8,4,1)>SC[T_O3]*2);  //活四远贵于两个活三
	clr();bd[3][3]=1;
	int low=pointVal(3,4,1);          //单子旁只有活二
	CHK(low<=SC[T_O2]);
	printf("t1 ok: O4=%d low=%d\n",SC[T_O4],low);
	//2. 双三:竖(6,8)(7,8)+横(8,6)(8,7),交点(8,8)
	clr();bd[6][8]=bd[7][8]=1;bd[8][6]=bd[8][7]=1;
	CHK(pointVal(8,8,1)==SC_D3);
	printf("t2 ok: d3=%d\n",pointVal(8,8,1));
	//3. 四三:横(8,4-6)黑+(8,3)白堵,竖(6,7)(7,7),交点(8,7)
	clr();bd[8][3]=2;bd[8][4]=bd[8][5]=bd[8][6]=1;bd[6][7]=bd[7][7]=1;
	int v43=pointVal(8,7,1);
	CHK(v43==SC_43);
	printf("t3 ok: 43=%d\n",v43);
	//4. 双四:横(8,4-6)黑+(8,3)白,竖(5,7)(6,7)(7,7),交点(8,7)=冲四+活四
	clr();bd[8][3]=2;bd[8][4]=bd[8][5]=bd[8][6]=1;bd[5][7]=bd[6][7]=bd[7][7]=1;
	int vd4=pointVal(8,7,1);
	CHK(vd4>=SC_D4); //双四至少SC_D4;若某方向已成活四,pointVal按"已有活四"给更高分
	printf("t4 ok: d4=%d\n",vd4);
	//5. 黑白优劣:黑活三→正分,白活三→负分(黑方视角)
	clr();bd[8][5]=bd[8][6]=bd[8][7]=1;evRebuild(); //增量路径
	int sB=evaluate(4);
	CHK(sB>0);
	clr();bd[8][5]=bd[8][6]=bd[8][7]=2;evRebuild();
	int sW=evaluate(4);
	CHK(sW<0);
	printf("t5 ok: black=%d white=%d\n",sB,sW);
	//6. 对称性:同一盘面 ply 不同必须同分。评估值里绝不能掺"行棋方/手数"偏置,
	//   否则minimax失效(曾经按行棋方x1.25、黑开局x1.5,导致黑方反而下不过白方)
	clr();bd[8][5]=bd[8][6]=bd[8][7]=1;evRebuild();
	int sEarly=evaluate(4),sLate=evaluate(30);
	CHK(sEarly==sLate);
	//7. 行棋方无关:翻转pl不得影响评估
	pl=1;int s1=evaluate(10);
	pl=2;int s2=evaluate(10);
	CHK(s1==s2);
	pl=1;
	printf("t6 ok: symmetric early=%d late=%d, pl-independent=%d\n",sEarly,sLate,s1);
	//8. 增量正确性: 随机对局(put/evOnPut + evOnUndo 配对)后缓存必须等于全盘重算
	//   这一条是增量评估的生命线: 缓存一错位, evaluate 就悄悄返回别的局面的分
	srand(12345);
	{
		clr();evRebuild();
		vector<pair<int,int> >hist;
		for(int step=0;step<400;step++){
			int op=rand()%3;
			if(op<2){ //落子(用 put 的完整流程: 手工模拟 sPut 的 bd/ev 配对)
				int tries=0,x,y;
				do{x=rand()%N+1;y=rand()%N+1;}while(bd[x][y]&&++tries<1000);
				if(bd[x][y])continue;
				bd[x][y]=1+(step&1);pl=3-pl;
				evOnPut(x,y);
				hist.push_back(make_pair(x,y));
			}else if(!hist.empty()){ //撤子
				int x=hist.back().first,y=hist.back().second;
				hist.pop_back();
				int cc=bd[x][y];
				bd[x][y]=0;pl=3-pl;
				evOnUndo(x,y,cc);
			}
			if(step%7==0)CHK(evSelfCheck()); //边走边查
		}
		CHK(evSelfCheck());
		printf("t8 ok: incremental cache consistent over 400 random ops\n");
	}
	//9. 增量分值=全量分值+截断: evSelfCheck 已逐格比对类别并比对总和,
	//   这里再验证 evaluate() 的输出 = clamp(运行总和, ±1e6), 防止截断逻辑走样
	{
		clr();evRebuild();
		vector<pair<int,int> >hist;
		for(int step=0;step<60;step++){
			int tries=0,x,y;
			do{x=rand()%N+1;y=rand()%N+1;}while(bd[x][y]&&++tries<1000);
			if(bd[x][y])break;
			bd[x][y]=1+(step&1);pl=3-pl;
			evOnPut(x,y);
			hist.push_back(make_pair(x,y));
			CHK(evSelfCheck());
		}
		long long full=0; //手工全盘净和(与 cellNetVal 同式)
		for(int x=1;x<=N;x++)for(int y=1;y<=N;y++){
			if(bd[x][y])continue;
			int cb=classifyPointPub(x,y,1),cw=classifyPointPub(x,y,2);
			if(cb<9)full+=pointVal(x,y,1);
			if(cw<9)full-=pointVal(x,y,2);
		}
		long long clamped=full;
		if(clamped>1000000)clamped=1000000;
		if(clamped<-1000000)clamped=-1000000;
		CHK(evaluate(5)==(int)clamped);
		printf("t9 ok: inc=%d fullsum=%lld(clamped %lld)\n",evaluate(5),full,clamped);
	}
	printf("eval: ALL PASS\n");
	return 0;
}
