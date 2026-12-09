// diag_scene.cpp - temporary diagnostic for the sparse-position screenshot.
// ASCII-only comments on purpose: this project's sources are GBK encoded.
// Build: g++ -O2 -std=c++11 src/board.cpp src/threat.cpp src/eval.cpp tools/diag_scene.cpp -o diag_scene.exe
// Usage: EVALW=<weights file> ./diag_scene.exe
#include<bits/stdc++.h>
using namespace std;
#include"board.h"
#include"eval.h"
struct Row{int x,y,cls,dist;long long d;};
static int nearDist(int x,int y,int c){
	int best=99;
	for(int a=1;a<=N;a++)for(int b=1;b<=N;b++)
		if(bd[a][b]==c)best=min(best,max(abs(a-x),abs(b-y)));
	return best;
}
int main(){
	clr();
	// Screenshot 0-based: black (7,7)(7,10), white (6,6)(7,8). Engine is 1-based.
	bd[8][8]=1;bd[8][11]=1;bd[7][7]=2;bd[8][9]=2;
	syncBBox();
	evRebuild();
	long long base=evaluate(0);
	const char*CN[10]={"FIVE","O4","F4","D4","43","D3","O3","S3","O2","N"};
	int cb[10]={0},cw[10]={0};
	for(int x=1;x<=N;x++)for(int y=1;y<=N;y++){
		if(bd[x][y])continue;
		cb[classifyPointPub(x,y,1)]++;
		cw[classifyPointPub(x,y,2)]++;
	}
	printf("W:");for(int k=0;k<9;k++)printf(" %d",gW[k]);printf("\n");
	printf("base(black-white)=%lld\n",base);
	printf("CLASS  #B  #W   WVAL    Bsum     Wsum\n");
	for(int k=0;k<10;k++){
		int w=k<9?gW[k]:0;
		printf("%-5s %3d %3d %7d %8d %8d\n",CN[k],cb[k],cw[k],w,cb[k]*w,-cw[k]*w);
	}
	vector<Row>rs;
	for(int x=1;x<=N;x++)for(int y=1;y<=N;y++){
		if(bd[x][y])continue;
		int cls=classifyPointPub(x,y,1);
		int dist=nearDist(x,y,1);
		bd[x][y]=1;evOnPut(x,y);
		long long s=evaluate(0);
		bd[x][y]=0;evOnUndo(x,y,1);
		rs.push_back({x,y,cls,dist,s-base});
	}
	sort(rs.begin(),rs.end(),[](const Row&a,const Row&b){return a.d>b.d;});
	printf("\nTOP 18 candidate moves (play BLACK, delta of full-board evaluate)\n");
	printf("rank  pos(0based)  delta     class  distToBlack\n");
	for(int i=0;i<18&&i<(int)rs.size();i++){
		Row&r=rs[i];
		printf("%2d    (%2d,%2d)  %9lld  %-5s    %d\n",i+1,r.x-1,r.y-1,r.d,CN[r.cls],r.dist);
	}
	int rankFar=-1;
	for(int i=0;i<(int)rs.size();i++)if(rs[i].x==11&&rs[i].y==11){rankFar=i+1;break;}
	printf("\n(10,10) rank=%d\n",rankFar);
	long long bn=-(1LL<<60),bf=-(1LL<<60);int bx=0,by=0,fx=0,fy=0;
	for(auto&r:rs){
		if(r.dist<=1&&r.d>bn){bn=r.d;bx=r.x;by=r.y;}
		if(r.dist>=3&&r.d>bf){bf=r.d;fx=r.x;fy=r.y;}
	}
	printf("best adjacent: (%d,%d) %lld | best far: (%d,%d) %lld\n",bx-1,by-1,bn,fx-1,fy-1,bf);
	int nz=0;for(auto&r:rs)if(r.d==0)nz++;
	printf("zero-delta empty points: %d / %d\n",nz,(int)rs.size());
	return 0;
}
