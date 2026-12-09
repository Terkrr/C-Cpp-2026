#include<bits/stdc++.h>
using namespace std;
#include"board.h"
#include"threat.h"
#include"eval.h"

//只读探针: 候选点打分
//  d1 = 落子后行棋方视角静态分（=当前 evaluate 口径）
//  d2 = 落子后让对手走最佳应手，再取行棋方视角静态分（一步前瞻）
//用法: probe_eval.exe < 局面.txt  (BOARD 协议 0-index)

static int stmG;

//对方最佳应手(返回我方视角分, 越大越好)
static int replyScore(){
	int opp=3-pl;
	int best=-(1<<30);
	int x0,x1,y0,y1;scanRange(x0,x1,y0,y1,2);
	for(int i=x0;i<=x1;i++)for(int j=y0;j<=y1;j++){
		if(bd[i][j]||!nearStone(i,j))continue;
		pl=opp;put(i,j);evOnPut(i,j);
		int v=evalStm(stmG,0);
		bd[i][j]=0;evOnUndo(i,j,3-pl);pl=3-pl;
		if(v>best)best=v;
	}
	return best;
}

int main(){
	string line;
	int x,y,c;bool inB=false;
	while(getline(cin,line)){
		if(line=="BOARD"){inB=true;continue;}
		if(line=="DONE")break;
		if(!inB)continue;
		if(sscanf(line.c_str(),"%d,%d,%d",&x,&y,&c)==3)bd[x+1][y+1]=c;
	}
	syncBBox();evRebuild();
	int c1=0,c2=0;
	for(int i=1;i<=N;i++)for(int j=1;j<=N;j++){if(bd[i][j]==1)c1++;else if(bd[i][j]==2)c2++;}
	stmG=(c1<=c2)?1:2;
	printf("stones=%d stm=%d(%s)\n",c1+c2,stmG,stmG==1?"black":"white");

	struct C{int x,y,d1,d2;};
	vector<C> v;
	int sx0,sx1,sy0,sy1;scanRange(sx0,sx1,sy0,sy1,2);
	for(int i=sx0;i<=sx1;i++)for(int j=sy0;j<=sy1;j++){
		if(bd[i][j]||!nearStone(i,j))continue;
		pl=stmG;put(i,j);evOnPut(i,j);
		int d1=evalStm(stmG,0);
		int d2=replyScore();
		bd[i][j]=0;evOnUndo(i,j,3-pl);pl=3-pl;
		C t;t.x=i-1;t.y=j-1;t.d1=d1;t.d2=d2;v.push_back(t);
	}
	sort(v.begin(),v.end(),[](const C&a,const C&b){return a.d2>b.d2;});
	if(v.empty()){puts("no candidate");return 0;}
	int b2=v[0].d2;
	printf("%-9s %-9s %-8s %-9s %s\n","point","d2(1ply)","d(d2)","d1(static)","d(d1)");
	for(size_t i=0;i<v.size();i++)
		printf("(%-2d,%-2d)  %-9d %-8d %-9d %d\n",v[i].x,v[i].y,v[i].d2,b2-v[i].d2,v[i].d1,v[0].d2-v[i].d2);
	return 0;
}
